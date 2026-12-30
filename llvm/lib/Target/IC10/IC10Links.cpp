//===-- IC10Links.cpp - Values that chips share -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A chip publishes one structure in its own stack, and other chips read it from
// there: see __ic10_publish and __ic10_fetch in ic10_functions.h.
//
// The structure lies at the start of the stack, before all data of the program,
// so that its place depends on nothing but its type:
//
//   | 0: unused | mark | the fields, each at its offset in the structure |
//
// The mark is a number made from the name and the fields of the type. A reader
// that does not find it has another program before it, or one that has not
// published anything yet. It is 0 while the fields change, because a chip can
// run out of its 128 lines in the middle.
//
// Only the types of the variables tell where the fields are, so this happens
// before the optimizer takes them apart. Reading a field is a call without side
// effects: the optimizer drops the ones that the program does not use.
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "IC10IRPasses.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Operator.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Support/CRC.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Path.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;
using namespace llvm::PatternMatch;

static cl::opt<bool>
    IsProject("ic10-project", cl::Hidden,
              cl::desc("Report variables that several chips would share"));

static constexpr unsigned MarkCell = IC10FirstCell;
static constexpr unsigned FieldsCell = MarkCell + 1;

unsigned llvm::getIC10FirstFreeCell(const Module &M) {
  auto *Size =
      mdconst::extract_or_null<ConstantInt>(M.getModuleFlag(IC10PublishedFlag));
  return IC10FirstCell + (Size ? Size->getZExtValue() : 0);
}

namespace {
struct Field {
  Type *Ty;
  uint64_t Offset;
};

/// A type that chips share.
struct Layout {
  SmallVector<Field, 8> Fields;
  uint64_t Size = 0;
  uint32_t Mark = 0;
};

class LinkExpander {
  Module &M;
  LLVMContext &Ctx;
  const DataLayout &DL;
  Type *DoubleTy, *IntTy;
  std::optional<Layout> Published;

public:
  explicit LinkExpander(Module &M)
      : M(M), Ctx(M.getContext()), DL(M.getDataLayout()),
        DoubleTy(Type::getDoubleTy(Ctx)), IntTy(Type::getInt32Ty(Ctx)) {}

  void expandPublish(CallBase &Call);
  void expandFetch(CallBase &Call, bool ById);

private:
  void error(CallBase &Call, const Twine &Msg);
  StringRef collect(Type *Ty, uint64_t Offset, Layout &L);
  std::optional<Layout> getLayout(CallBase &Call, Value *&V);
  Value *toInt(IRBuilder<> &B, Value *V);
  Value *call(IRBuilder<> &B, StringRef Name, Type *Ret, ArrayRef<Value *> Args);
  void poke(IRBuilder<> &B, unsigned Cell, Value *V);
};
} // namespace

void LinkExpander::error(CallBase &Call, const Twine &Msg) {
  Ctx.diagnose(DiagnosticInfoUnsupported(*Call.getFunction(), Msg,
                                         Call.getDebugLoc()));
}

/// Adds the fields of Ty. Returns what is wrong with it, if anything.
StringRef LinkExpander::collect(Type *Ty, uint64_t Offset, Layout &L) {
  if (auto *ST = dyn_cast<StructType>(Ty)) {
    if (ST->isOpaque())
      return "an unknown type";
    const StructLayout *SL = DL.getStructLayout(ST);
    // In Swift, bytes that are not of a type such as UInt8 are padding or the
    // values of an enumeration, whose name ends with O, or of an optional.
    bool IsSwift = M.getModuleFlag(IC10AdoptedFlag);
    StringRef Name = ST->hasName() ? ST->getName() : "";
    bool IsEnum = IsSwift && (Name.ends_with("O") || Name.ends_with("Sg"));
    if (IsEnum && SL->getSizeInBytes() > 1)
      return "an optional or an enumeration with values";
    for (unsigned I = 0, E = ST->getNumElements(); I != E; ++I) {
      Type *Element = ST->getElementType(I);
      if (IsSwift && !IsEnum && Element->isArrayTy() &&
          Element->getArrayElementType()->isIntegerTy(8))
        continue;
      if (StringRef Bad = collect(Element, Offset + SL->getElementOffset(I), L);
          !Bad.empty())
        return Bad;
    }
    return "";
  }
  if (auto *AT = dyn_cast<ArrayType>(Ty)) {
    Type *Element = AT->getElementType();
    uint64_t Stride = DL.getTypeAllocSize(Element);
    for (uint64_t I = 0, E = AT->getNumElements(); I != E; ++I)
      if (StringRef Bad = collect(Element, Offset + I * Stride, L);
          !Bad.empty())
        return Bad;
    return "";
  }
  if (Ty->isPointerTy())
    return "a pointer";
  if (!Ty->isDoubleTy() && !Ty->isFloatTy() &&
      !(Ty->isIntegerTy() && Ty->getIntegerBitWidth() <= 32))
    return "a number of more than 32 bits that is not a double";
  L.Fields.push_back({Ty, Offset});
  return "";
}

/// The layout of the variable that V points to. V becomes the variable.
std::optional<Layout> LinkExpander::getLayout(CallBase &Call, Value *&V) {
  // Swift turns pointers into integers and back.
  Value *Before;
  do {
    Before = V;
    V = V->stripPointerCasts();
    if (match(V, m_IntToPtr(m_PtrToInt(m_Value()))))
      V = cast<Operator>(cast<Operator>(V)->getOperand(0))->getOperand(0);
  } while (V != Before);
  Type *Ty = nullptr;
  if (auto *Var = dyn_cast<AllocaInst>(V))
    Ty = Var->getAllocatedType();
  else if (auto *Arg = dyn_cast<Argument>(V))
    Ty = Arg->getParamStructRetType();
  if (!Ty) {
    error(Call, "only the value of a local variable can be shared with chips");
    return std::nullopt;
  }
  Layout L;
  if (StringRef Bad = collect(Ty, 0, L); !Bad.empty()) {
    error(Call, "values for other chips cannot contain " + Bad);
    return std::nullopt;
  }
  L.Size = DL.getTypeAllocSize(Ty);

  std::string Text;
  raw_string_ostream OS(Text);
  if (auto *ST = dyn_cast<StructType>(Ty); ST && ST->hasName()) {
    // A second type with the same name gets a number at the end.
    auto [Name, Number] = ST->getName().rsplit('.');
    OS << (!Number.empty() && all_of(Number, isDigit) ? Name : ST->getName());
  }
  for (const Field &F : L.Fields)
    OS << ' ' << F.Offset << (F.Ty->isIntegerTy() ? 'i' : 'f')
       << F.Ty->getScalarSizeInBits();
  // Positive and never 0.
  L.Mark = (crc32(arrayRefFromStringRef(Text)) & 0x7fffffff) | 1;
  return L;
}

Value *LinkExpander::call(IRBuilder<> &B, StringRef Name, Type *Ret,
                          ArrayRef<Value *> Args) {
  SmallVector<Type *, 3> Types;
  for (Value *V : Args)
    Types.push_back(V->getType());
  FunctionCallee F = M.getOrInsertFunction(
      ("__ic10_" + Name).str(), FunctionType::get(Ret, Types, false));
  return B.CreateCall(F, Args);
}

/// The integer in a cell. The value is one already, so this takes no line.
Value *LinkExpander::toInt(IRBuilder<> &B, Value *V) {
  auto *F = cast<Function>(
      M.getOrInsertFunction(IC10ToLowName, IntTy, DoubleTy).getCallee());
  F->setDoesNotAccessMemory();
  F->setDoesNotThrow();
  F->setSpeculatable();
  F->addFnAttr(Attribute::WillReturn);
  F->addFnAttr(Attribute::NoCallback);
  return B.CreateCall(F, V);
}

void LinkExpander::poke(IRBuilder<> &B, unsigned Cell, Value *V) {
  call(B, "poke", B.getVoidTy(), {B.getInt32(Cell), V});
}

/// void __ic10_publish(const void *value, int size, const char *type)
void LinkExpander::expandPublish(CallBase &Call) {
  Value *From = Call.getArgOperand(0);
  std::optional<Layout> L = getLayout(Call, From);
  if (!L)
    return;
  if (Published && Published->Mark != L->Mark)
    return error(Call, "a chip can publish values of one type only");
  Published = L;

  IRBuilder<> B(&Call);
  Constant *Zero = ConstantFP::get(DoubleTy, 0);
  // All loads first: the optimizer then sees plain values.
  SmallVector<Value *, 8> Values;
  for (const Field &F : L->Fields) {
    Value *V = B.CreateLoad(
        F.Ty, B.CreateConstInBoundsGEP1_32(B.getInt8Ty(), From, F.Offset));
    if (F.Ty->isFloatTy())
      V = B.CreateFPExt(V, DoubleTy);
    else if (F.Ty->isIntegerTy())
      // The same numbers as in the memory of the chip.
      V = B.CreateSIToFP(B.CreateZExt(V, IntTy), DoubleTy);
    Values.push_back(V);
  }
  poke(B, MarkCell, Zero);
  for (auto [F, V] : zip(L->Fields, Values))
    poke(B, FieldsCell + F.Offset, V);
  poke(B, MarkCell, ConstantFP::get(DoubleTy, L->Mark));
  if (!M.getModuleFlag(IC10PublishedFlag))
    M.addModuleFlag(Module::Override, IC10PublishedFlag,
                    uint32_t(FieldsCell - IC10FirstCell + L->Size));
}

/// int __ic10_fetch(int port, void *out, int size, const char *type)
/// int __ic10_fetch_id(double id, void *out, int size, const char *type)
void LinkExpander::expandFetch(CallBase &Call, bool ById) {
  Value *Chip = Call.getArgOperand(0), *To = Call.getArgOperand(1);
  std::optional<Layout> L = getLayout(Call, To);
  if (!L) {
    Call.replaceAllUsesWith(ConstantInt::get(IntTy, 0));
    return;
  }
  Constant *Zero = ConstantFP::get(DoubleTy, 0);
  auto Get = [&](IRBuilder<> &B, unsigned Cell) {
    return call(B, ById ? "get_id" : "get", DoubleTy,
                {Chip, B.getInt32(Cell)});
  };

  // An access to nothing would stop the chip, and a lookup by name without a
  // result is an infinity below 0.
  BasicBlock *Start = Call.getParent();
  IRBuilder<> B(&Call);
  FastMathFlags NoNaNs;
  NoNaNs.setNoNaNs(); // Both have no way to give one.
  B.setFastMathFlags(NoNaNs);
  Value *Exists =
      ById ? B.CreateFCmpOGT(Chip, Zero)
           : B.CreateFCmpUNE(call(B, "is_connected", DoubleTy, {Chip}), Zero);
  Instruction *HasChip = SplitBlockAndInsertIfThen(Exists, &Call, false);
  BasicBlock *Check = HasChip->getParent();
  B.SetInsertPoint(HasChip);
  Value *Matches = B.CreateFCmpOEQ(Get(B, MarkCell),
                                   ConstantFP::get(DoubleTy, L->Mark));
  Instruction *HasValue = SplitBlockAndInsertIfThen(Matches, HasChip, false);
  BasicBlock *CheckEnd = HasChip->getParent();
  B.SetInsertPoint(HasValue);
  for (const Field &F : L->Fields) {
    Value *V = Get(B, FieldsCell + F.Offset);
    if (F.Ty->isIntegerTy())
      V = toInt(B, V);
    if (F.Ty->isFloatTy()) {
      V = B.CreateFPTrunc(V, F.Ty);
    } else if (F.Ty->isIntegerTy() && !F.Ty->isIntegerTy(32)) {
      unsigned Bits = F.Ty->getIntegerBitWidth();
      cast<CallInst>(V)->addRangeRetAttr(
          ConstantRange(APInt(32, 0), APInt(32, 1u << Bits)));
      V = B.CreateTrunc(V, F.Ty, "", /*IsNUW=*/true);
    }
    B.CreateStore(V,
                  B.CreateConstInBoundsGEP1_32(B.getInt8Ty(), To, F.Offset));
  }

  B.SetInsertPoint(Call.getParent(), Call.getParent()->begin());
  PHINode *Result = B.CreatePHI(IntTy, 2);
  Result->addIncoming(B.getInt32(0), Start);
  // The block after the inner condition: 1 if it was true.
  B.SetInsertPoint(HasChip);
  assert(Check != CheckEnd && "the block was split");
  PHINode *Inner = PHINode::Create(IntTy, 2, "", CheckEnd->begin());
  Inner->addIncoming(B.getInt32(0), Check);
  Inner->addIncoming(B.getInt32(1), HasValue->getParent());
  Result->addIncoming(Inner, CheckEnd);
  Call.replaceAllUsesWith(Result);
}

void llvm::expandIC10Links(Module &M) {
  LinkExpander Expander(M);
  struct {
    const char *Name;
    unsigned Args;
  } Functions[] = {{"__ic10_publish", 3},
                   {"__ic10_fetch", 4},
                   {"__ic10_fetch_id", 4}};
  for (auto [Name, Args] : Functions) {
    Function *F = M.getFunction(Name);
    if (!F || !F->isDeclaration() || F->arg_size() != Args)
      continue;
    for (User *U : make_early_inc_range(F->users())) {
      auto *Call = dyn_cast<CallInst>(U);
      if (!Call || Call->getCalledOperand() != F)
        continue;
      if (F->getReturnType()->isVoidTy())
        Expander.expandPublish(*Call);
      else
        Expander.expandFetch(*Call, F->getArg(0)->getType()->isDoubleTy());
      Call->eraseFromParent();
    }
  }
}

//===----------------------------------------------------------------------===//
// Variables that chips would share
//===----------------------------------------------------------------------===//

/// Whether something may write to the variable that V points to.
static bool mayChange(const Value *V) {
  return any_of(V->uses(), [](const Use &U) {
    const User *I = U.getUser();
    if (isa<LoadInst>(I))
      return false;
    if (isa<GEPOperator, AddrSpaceCastOperator>(I))
      return mayChange(I);
    if (auto *Call = dyn_cast<CallBase>(I); Call && Call->isDataOperand(&U)) {
      unsigned N = Call->getDataOperandNo(&U);
      return !Call->onlyReadsMemory(N) || !Call->doesNotCapture(N);
    }
    return true;
  });
}

void llvm::checkIC10SharedVariables(Module &M) {
  Function *Main = M.getFunction("main");
  if (!IsProject || !Main)
    return;
  // Everything that the code of this chip mentions.
  SetVector<const Value *> Seen;
  Seen.insert(Main);
  for (unsigned I = 0; I != Seen.size(); ++I) {
    const Value *V = Seen[I];
    auto Add = [&](const User &U) {
      for (const Value *Op : U.operands())
        if (isa<Constant>(Op) && !isa<ConstantData>(Op))
          Seen.insert(Op);
    };
    if (auto *F = dyn_cast<Function>(V))
      for (const llvm::Instruction &Inst : instructions(*F))
        Add(Inst);
    else
      Add(*cast<User>(V));
  }
  for (const Value *V : Seen) {
    auto *Var = dyn_cast<GlobalVariable>(V);
    if (!Var || Var->isConstant() || !mayChange(Var))
      continue;
    std::string Name = Var->getName().str(), Where;
    SmallVector<DIGlobalVariableExpression *, 1> Info;
    Var->getDebugInfo(Info);
    if (!Info.empty()) {
      const DIGlobalVariable *DI = Info[0]->getVariable();
      Name = DI->getName();
      Where = (sys::path::filename(DI->getFilename()) + ":" +
               Twine(DI->getLine()) + ": ")
                  .str();
    }
    M.getContext().emitError(
        Where + "variable '" + Name +
        "' keeps its value outside of a chip. In the game every chip has its "
        "own copy, in the simulator they share it. Move it into the chip, or "
        "make it const");
  }
}
