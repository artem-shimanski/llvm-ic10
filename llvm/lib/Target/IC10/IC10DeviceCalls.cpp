//===-- IC10DeviceCalls.cpp - Device access by plain functions -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Languages without the assembly macros of ic10.h reach devices through the
// functions of ic10_functions.h. They have no body: a call becomes a single
// instruction,
//
//   __ic10_load(0, "Temperature")   ->   l r0 d0 Temperature
//
// Names of logic types are operands of the instruction, not data, so the
// strings have to be known here. This file knows no list of names.
//
// Two passes do this. The first runs before the optimizer and tells it what
// the functions do and that nothing but `main` is visible from outside. The
// second runs before instruction selection and writes the instructions, as
// inline assembly.
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "IC10IRPasses.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InlineAsm.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Module.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/IPO/Internalize.h"

using namespace llvm;

#define DEBUG_TYPE "ic10-device-calls"

static constexpr StringRef Prefix = "__ic10_";
static constexpr StringRef HashName = "hash";
static constexpr int HousingPort = -1;
static constexpr int NamedPort = -2; // Device in sdk/swift/IC10.swift.

// The instruction for a function, or an empty string. In place of the operands:
//   %r  the result
//   %p  a port: d0 or dr0
//   %v  a number or a register
//   %t  a string literal: the name of a logic type or of a batch mode
//   %n  a register with the number of a logic type
static StringRef getInstruction(StringRef Function) {
  return StringSwitch<StringRef>(Function)
      .Case("load", "l %r %p %t")
      .Case("store", "s %p %t %v")
      .Case("load_type", "l %r %p %n")
      .Case("store_type", "s %p %n %v")
      .Case("load_slot", "ls %r %p %v %t")
      .Case("store_slot", "ss %p %v %t %v")
      .Case("is_connected", "sdse %r %p")
      .Case("load_id", "l %r %v %t")
      .Case("store_id", "s %v %t %v")
      .Case("load_batch", "lb %r %v %t %t")
      .Case("store_batch", "sb %v %t %v")
      .Case("load_batch_named", "lbn %r %v %v %t %t")
      .Case("store_batch_named", "sbn %v %v %t %v")
      .Case("load_batch_slot", "lbs %r %v %v %t %t")
      // Cells of the stack of another chip and of the own one. Only
      // IC10Links.cpp makes these.
      .Case("get", "get %r %p %v")
      .Case("get_id", "getd %r %v %v")
      .Case("poke", "poke %v %v")
      .Case("yield", "yield")
      .Case("sleep", "sleep %v")
      .Case("random", "rand %r")
      .Default("");
}

/// The name behind the prefix if F is one of the functions.
static StringRef getDeviceFunction(const Function &F) {
  StringRef Name = F.getName();
  if (!F.isDeclaration() || !Name.consume_front(Prefix))
    return "";
  return Name == HashName || !getInstruction(Name).empty() ? Name : "";
}

//===----------------------------------------------------------------------===//
// Before the optimizer
//===----------------------------------------------------------------------===//

/// What the chip can do instead of a call to the C library.
static Intrinsic::ID getMathIntrinsic(StringRef Name) {
  return StringSwitch<Intrinsic::ID>(Name)
      .Case("sqrt", Intrinsic::sqrt)
      .Case("sin", Intrinsic::sin)
      .Case("cos", Intrinsic::cos)
      .Case("tan", Intrinsic::tan)
      .Case("asin", Intrinsic::asin)
      .Case("acos", Intrinsic::acos)
      .Case("atan", Intrinsic::atan)
      .Case("atan2", Intrinsic::atan2)
      .Case("exp", Intrinsic::exp)
      .Case("log", Intrinsic::log)
      .Case("pow", Intrinsic::pow)
      .Case("floor", Intrinsic::floor)
      .Case("ceil", Intrinsic::ceil)
      .Case("trunc", Intrinsic::trunc)
      .Case("round", Intrinsic::round)
      .Case("rint", Intrinsic::rint)
      .Case("fabs", Intrinsic::fabs)
      .Default(Intrinsic::not_intrinsic);
}

static void replaceMathCalls(Function &F) {
  bool IsRemainder = F.getName() == "fmod";
  Intrinsic::ID ID = getMathIntrinsic(F.getName());
  FunctionType *Ty = F.getFunctionType();
  if (!F.isDeclaration() || (!ID && !IsRemainder) || Ty->isVarArg() ||
      !Ty->getReturnType()->isDoubleTy() ||
      Ty->getNumParams() !=
          (ID == Intrinsic::pow || ID == Intrinsic::atan2 || IsRemainder ? 2
                                                                         : 1) ||
      !all_of(Ty->params(), [](Type *P) { return P->isDoubleTy(); }))
    return;
  for (User *U : make_early_inc_range(F.users())) {
    auto *Call = dyn_cast<CallInst>(U);
    if (!Call || Call->getCalledOperand() != &F)
      continue;
    IRBuilder<> B(Call);
    SmallVector<Value *, 2> Args(Call->args());
    Value *V = IsRemainder ? B.CreateFRem(Args[0], Args[1])
                           : B.CreateIntrinsic(ID, {Call->getType()}, Args);
    Call->replaceAllUsesWith(V);
    Call->eraseFromParent();
  }
}

/// Frontends that do not know IC10 emit modules for a similar 32-bit target.
/// Sizes and offsets that they have computed stay valid, because the chip needs
/// no alignment. Only a structure with implicit padding would now shrink.
static void adoptModule(Module &M, const DataLayout &Layout) {
  const DataLayout Old = M.getDataLayout();
  if (Old == Layout || Old.getStringRepresentation().empty())
    return;
  LLVMContext &Ctx = M.getContext();
  if (Old.isBigEndian() || Old.getPointerSizeInBits() != 32)
    return Ctx.emitError("a module for a target that is too different from "
                         "IC10: 32-bit little-endian is needed");
  for (StructType *Ty : M.getIdentifiedStructTypes()) {
    if (Ty->isOpaque() || !Ty->isSized() ||
        Old.getStructLayout(Ty)->getSizeInBytes() ==
            Layout.getStructLayout(Ty)->getSizeInBytes())
      continue;
    Ctx.emitError("structure '" + Ty->getName() +
                  "' has padding, which IC10 lays out differently: declare it "
                  "as packed or put the largest fields first");
  }
  M.setDataLayout(Layout);
  M.addModuleFlag(Module::Override, IC10AdoptedFlag, 1);
  for (Function &F : M) {
    replaceMathCalls(F);
    for (Attribute::AttrKind Kind :
         {Attribute::StackProtect, Attribute::StackProtectStrong,
          Attribute::StackProtectReq})
      F.removeFnAttr(Kind);
    // Lines are scarce here, whatever counts on the other target.
    if (!F.isDeclaration() && !F.hasOptNone()) {
      F.addFnAttr(Attribute::OptimizeForSize);
      F.addFnAttr(Attribute::MinSize);
    }
  }
}

PreservedAnalyses IC10PreparePass::run(Module &M, ModuleAnalysisManager &) {
  adoptModule(M, Layout);
  expandIC10Links(M);
  for (Function &F : M) {
    StringRef Name = getDeviceFunction(F);
    if (Name.empty())
      continue;
    F.setDoesNotThrow();
    F.addFnAttr(Attribute::NoCallback);
    if (Name == HashName) {
      F.setDoesNotAccessMemory();
      F.addFnAttr(Attribute::WillReturn);
    } else {
      F.setOnlyAccessesInaccessibleMemory();
      if (Name.starts_with("get")) { // Fields that nobody uses cost nothing.
        F.setOnlyReadsMemory();
        F.addFnAttr(Attribute::WillReturn);
      }
    }
    // Two calls that differ in a string must not become one call with a string
    // that is chosen at run time.
    if (Name == "poke" || Name.starts_with("get"))
      continue; // These have no strings.
    for (User *U : F.users())
      if (auto *Call = dyn_cast<CallBase>(U))
        Call->addFnAttr(Attribute::NoMerge);
  }

  // There is no linker, so everything else belongs to the program.
  Function *Main = M.getFunction("main");
  if (!Main || Main->isDeclaration())
    return PreservedAnalyses::none();
  for (StringRef Name : {"llvm.used", "llvm.compiler.used"})
    if (GlobalVariable *Used = M.getNamedGlobal(Name))
      Used->eraseFromParent();
  checkIC10SharedVariables(M);
  internalizeModule(M, [&](const GlobalValue &GV) { return &GV == Main; });
  // This lets variables of the program become registers.
  if (Main->use_empty())
    Main->setDoesNotRecurse();
  return PreservedAnalyses::none();
}

PreservedAnalyses IC10CheckHeapPass::run(Module &M, ModuleAnalysisManager &) {
  Function *Main = M.getFunction("main");
  if (!M.getModuleFlag(IC10AdoptedFlag) || !Main || Main->isDeclaration())
    return PreservedAnalyses::all();
  if (none_of(ArrayRef<StringRef>({"posix_memalign", "malloc", "free"}),
              [&](StringRef Name) {
                Function *F = M.getFunction(Name);
                return F && F->isDeclaration() && !F->use_empty();
              }))
    return PreservedAnalyses::all();
  M.getContext().emitError(
      "the program needs a heap, which IC10 does not have. Classes, strings, "
      "arrays that change and closures that outlive their function need one");
  // The rest is not worth compiling.
  for (Function &F : M)
    if (!F.isDeclaration() && &F != Main)
      F.deleteBody();
  Main->deleteBody();
  new UnreachableInst(M.getContext(),
                      BasicBlock::Create(M.getContext(), "", Main));
  return PreservedAnalyses::none();
}

//===----------------------------------------------------------------------===//
// Before instruction selection
//===----------------------------------------------------------------------===//

namespace {
class IC10DeviceCalls : public ModulePass {
public:
  static char ID;
  IC10DeviceCalls() : ModulePass(ID) {}

  StringRef getPassName() const override { return "IC10 Device Calls"; }
  bool runOnModule(Module &M) override;
};

/// Writes the assembly for one call.
class CallWriter {
  CallBase &Call;
  std::string Text;
  std::string Constraints;
  SmallVector<Value *, 4> Operands;
  bool Failed = false;

public:
  CallWriter(CallBase &Call) : Call(Call) {}
  bool replace(StringRef Instruction);
  bool replaceHash();

private:
  bool finish();
  void error(const Twine &Msg);
  void addOperand(Value *V, StringRef Constraint);
  void addPort(Value *V);
  void addValue(Value *V);
  void addName(Value *V);
  void addHash(CallBase &Hash);
};
} // namespace

char IC10DeviceCalls::ID = 0;

INITIALIZE_PASS(IC10DeviceCalls, DEBUG_TYPE, "IC10 Device Calls", false, false)

ModulePass *llvm::createIC10DeviceCallsPass() { return new IC10DeviceCalls(); }

void CallWriter::error(const Twine &Msg) {
  Failed = true;
  Call.getContext().diagnose(DiagnosticInfoUnsupported(
      *Call.getFunction(), Msg + Call.getCalledFunction()->getName(),
      Call.getDebugLoc()));
}

void CallWriter::addOperand(Value *V, StringRef Constraint) {
  // Every register holds a double, and so does every operand of assembly.
  if (V->getType()->isIntegerTy())
    V = IRBuilder<>(&Call).CreateSIToFP(V, Type::getDoubleTy(V->getContext()));
  Text += '$';
  Text += utostr(Operands.size() + !Call.getType()->isVoidTy());
  if (!Constraints.empty())
    Constraints += ',';
  Constraints += Constraint;
  Operands.push_back(V);
}

void CallWriter::addPort(Value *V) {
  Text += 'd';
  auto *C = dyn_cast<ConstantInt>(V);
  if (!C)
    return addOperand(V, "r"); // dr0: the port with the number in r0.
  int64_t Port = C->getSExtValue();
  if (Port == HousingPort)
    Text += 'b';
  else if (Port >= 0 && Port <= 5)
    Text += itostr(Port);
  else if (Port == NamedPort)
    error("a device that is chosen by name does not support ");
  else
    error("there is no port " + Twine(Port) + " for ");
}

static CallBase *getHashCall(Value *V) {
  auto *Call = dyn_cast<CallBase>(V);
  Function *F = Call ? Call->getCalledFunction() : nullptr;
  return F && getDeviceFunction(*F) == HashName ? Call : nullptr;
}

void CallWriter::addHash(CallBase &Hash) {
  StringRef Name;
  if (!getConstantStringInfo(Hash.getArgOperand(0), Name))
    return error("a string that is not known at compile time in ");
  if (Name.contains('"') || !all_of(Name, isPrint))
    return error("a character that HASH cannot take in ");
  Text += "HASH(\"";
  for (char C : Name)
    Text += C == '$' ? StringRef("$$") : StringRef(&C, 1);
  Text += "\")";
}

void CallWriter::addValue(Value *V) {
  if (CallBase *Hash = getHashCall(V))
    addHash(*Hash);
  else
    addOperand(V, "rF");
}

void CallWriter::addName(Value *V) {
  StringRef Name;
  if (!getConstantStringInfo(V, Name))
    return error("a string that is not known at compile time in ");
  if (Name.empty() || !all_of(Name, [](char C) { return isAlnum(C); }))
    return error("'" + Name + "' is not a name for ");
  Text += Name;
}

bool CallWriter::finish() {
  if (Failed) {
    Call.replaceAllUsesWith(PoisonValue::get(Call.getType()));
    Call.eraseFromParent();
    return true;
  }
  SmallVector<Type *, 4> Types;
  for (Value *V : Operands)
    Types.push_back(V->getType());
  if (!Call.getType()->isVoidTy())
    Constraints = Constraints.empty() ? "=r" : "=r," + Constraints;
  auto *Asm = InlineAsm::get(FunctionType::get(Call.getType(), Types, false),
                             Text, Constraints, /*hasSideEffects=*/true);
  IRBuilder<> B(&Call);
  CallInst *New = B.CreateCall(Asm, Operands);
  New->setDoesNotThrow();
  Call.replaceAllUsesWith(New);
  Call.eraseFromParent();
  return true;
}

bool CallWriter::replace(StringRef Instruction) {
  // The declarations come from the program, so they can be wrong.
  bool HasResult = Instruction.contains("%r");
  if (Call.arg_size() != Instruction.count('%') - HasResult ||
      HasResult != Call.getType()->isDoubleTy() ||
      HasResult == Call.getType()->isVoidTy()) {
    error("wrong type of ");
    return finish();
  }
  auto Arg = Call.arg_begin();
  while (!Instruction.empty()) {
    auto [Before, After] = Instruction.split('%');
    Text += Before;
    if (After.empty())
      break;
    char Kind = After.front();
    Instruction = After.drop_front();
    if (Kind == 'r') {
      Text += "$0";
      continue;
    }
    Value *V = *Arg++;
    Type *Ty = V->getType();
    bool IsInt = Ty->isIntegerTy(32);
    if (Kind == 't' ? !Ty->isPointerTy()
                    : !IsInt && (Kind != 'v' || !Ty->isDoubleTy())) {
      error("wrong type of an argument of ");
      break;
    }
    if (Kind == 'p')
      addPort(V);
    else if (Kind == 't')
      addName(V);
    else if (Kind == 'n')
      addOperand(V, "r"); // The game is not known to take a number here.
    else
      addValue(V);
  }
  return finish();
}

bool CallWriter::replaceHash() {
  if (Call.arg_size() != 1 ||
      !Call.getArgOperand(0)->getType()->isPointerTy() ||
      !Call.getType()->isDoubleTy()) {
    error("wrong type of ");
    return finish();
  }
  Text = "move $0 ";
  addHash(Call);
  return finish();
}

bool IC10DeviceCalls::runOnModule(Module &M) {
  SmallVector<CallBase *, 32> Calls, Hashes;
  for (Function &F : M)
    for (Instruction &I : instructions(F)) {
      auto *Call = dyn_cast<CallBase>(&I);
      Function *Callee = Call ? Call->getCalledFunction() : nullptr;
      if (!Callee)
        continue;
      StringRef Name = getDeviceFunction(*Callee);
      if (!Name.empty())
        (Name == HashName ? Hashes : Calls).push_back(Call);
    }
  for (CallBase *Call : Calls)
    CallWriter(*Call).replace(
        getInstruction(getDeviceFunction(*Call->getCalledFunction())));
  // What is left of these is used as a value.
  for (CallBase *Hash : Hashes) {
    if (Hash->use_empty())
      Hash->eraseFromParent();
    else
      CallWriter(*Hash).replaceHash();
  }
  return !Calls.empty() || !Hashes.empty();
}
