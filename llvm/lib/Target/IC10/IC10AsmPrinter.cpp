//===-- IC10AsmPrinter.cpp - IC10 program writer -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The chip runs a plain list of instructions: there is no linker, no sections
// and no initialised data. This printer therefore buffers the text of every
// function, drops what `main` does not reach, places globals on the chip
// stack, writes code that initialises them, and only then resolves jump
// targets to line numbers.
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "IC10TargetMachine.h"
#include "MCTargetDesc/IC10InstPrinter.h"
#include "TargetInfo/IC10TargetInfo.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/IR/InlineAsm.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Support/Format.h"
#include <cmath>

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

// Limits of the in-game editor.
static constexpr unsigned MaxLines = 128;
static constexpr unsigned MaxBytes = 4096;
static constexpr unsigned MaxColumns = 90;

namespace {

/// A fragment of a program line, resolved once the layout is known.
struct Piece {
  enum KindTy {
    Text,
    Block,      // Line of a basic block in the same function.
    Skip,       // Line of this instruction plus Offset.
    Local,      // Line Offset of the same function.
    Global,     // Line of a function or cell of a variable, plus Offset.
    StackStart, // First cell after static data.
  } Kind;
  std::string Str;
  const GlobalValue *GV = nullptr;
  int64_t Offset = 0;

  Piece(StringRef S) : Kind(Text), Str(S) {}
  Piece(KindTy Kind, int64_t Offset, const GlobalValue *GV = nullptr)
      : Kind(Kind), GV(GV), Offset(Offset) {}
};
using Line = SmallVector<Piece, 4>;

struct FunctionCode {
  std::vector<Line> Lines;
  DenseMap<int, unsigned> BlockStart; // By block number.
  SetVector<const GlobalValue *> Refs;
  uint64_t StaticFrame = 0;

  /// Resolve Block and Skip pieces, then shorten the control flow.
  void finish();

private:
  bool threadJumps();
  bool removeDeadLines();
};

/// The initial contents of a variable, one entry per cell in use.
struct CellInit {
  uint64_t Offset;
  Piece Value;
  bool IsZero;
};

class IC10AsmPrinter : public AsmPrinter {
  MapVector<const Function *, FunctionCode> Functions;
  FunctionCode *Cur = nullptr;
  std::unique_ptr<MCInstPrinter> Names;

public:
  static char ID;

  IC10AsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "IC10 Assembly Printer"; }

  bool doInitialization(Module &M) override;
  bool runOnMachineFunction(MachineFunction &MF) override;
  bool doFinalization(Module &M) override;

private:
  Piece value(const MachineOperand &MO);
  Piece globalRef(const GlobalValue *GV, int64_t Offset);
  void addLine(StringRef Op, ArrayRef<Piece> Args = {});
  void emitInstr(const MachineInstr &MI);
  void emitBranch(const MachineInstr &MI);
  void emitAsmText(const MachineInstr &MI);

  bool flatten(const Constant *C, uint64_t Offset, const DataLayout &DL,
               SmallVectorImpl<CellInit> &Cells,
               SetVector<const GlobalValue *> &Refs);
};
} // namespace

char IC10AsmPrinter::ID = 0;

INITIALIZE_PASS(IC10AsmPrinter, "ic10-asm-printer", "IC10 Assembly Printer",
                false, false)

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeIC10AsmPrinter() {
  RegisterAsmPrinter<IC10AsmPrinter> X(getTheIC10Target());
}

//===----------------------------------------------------------------------===//
// Numbers
//===----------------------------------------------------------------------===//

/// The shortest decimal that reads back as V. The chip has no exponents.
static std::string formatNumber(double V) {
  if (std::isinf(V))
    return V > 0 ? "pinf" : "ninf";
  if (V == 0)
    return std::signbit(V) ? "-0" : "0";
  SmallString<40> S;
  for (int Precision = 0; Precision <= 16; ++Precision) {
    S.clear();
    raw_svector_ostream(S) << llvm::format("%.*e", Precision, V);
    double Back;
    if (!S.str().getAsDouble(Back) && Back == V)
      break;
  }
  auto [Mantissa, ExpStr] = S.str().split('e');
  int Exp = 0;
  ExpStr.consume_front("+");
  (void)ExpStr.getAsInteger(10, Exp);
  std::string Out = Mantissa.consume_front("-") ? "-" : "";
  std::string Digits;
  for (char C : Mantissa)
    if (C != '.')
      Digits += C;
  int Point = Exp + 1; // Digits before the decimal point.
  if (Point <= 0)
    return Out + "0." + std::string(-Point, '0') + Digits;
  if (Point >= int(Digits.size()))
    return Out + Digits + std::string(Point - Digits.size(), '0');
  return Out + Digits.substr(0, Point) + "." + Digits.substr(Point);
}

static double toDouble(const APFloat &V) {
  APFloat D = V;
  bool LosesInfo;
  D.convert(APFloat::IEEEdouble(), APFloat::rmNearestTiesToEven, &LosesInfo);
  return D.convertToDouble();
}

//===----------------------------------------------------------------------===//
// Jumps
//===----------------------------------------------------------------------===//

static bool isJump(const Line &L) {
  return L.size() == 2 && L[0].Kind == Piece::Text && L[0].Str == "j";
}

/// The line that L may jump to in the same function.
static Piece *getLocalTarget(Line &L) {
  return L.back().Kind == Piece::Local ? &L.back() : nullptr;
}

void FunctionCode::finish() {
  for (auto [Index, L] : enumerate(Lines))
    for (Piece &P : L) {
      if (P.Kind == Piece::Block)
        P = Piece(Piece::Local, BlockStart.lookup(P.Offset));
      else if (P.Kind == Piece::Skip)
        P = Piece(Piece::Local, int64_t(Index) + P.Offset);
    }
  // Late, because branches that take two lines hide jumps from the generic
  // passes: `blt a b +2; j X; j ra` is `blt a b ra; j X`.
  bool Changed;
  do {
    Changed = threadJumps();
    Changed |= removeDeadLines();
  } while (Changed);
}

/// Redirect jumps to jumps.
bool FunctionCode::threadJumps() {
  bool Changed = false;
  for (Line &L : Lines) {
    // The bound breaks out of `while (1);`.
    for (unsigned Hops = 0; Hops != Lines.size(); ++Hops) {
      Piece *Target = getLocalTarget(L);
      if (!Target || size_t(Target->Offset) >= Lines.size())
        break;
      const Line &Next = Lines[Target->Offset];
      if (!isJump(Next) || &Next == &L ||
          (Next[1].Kind == Piece::Local && Next[1].Offset == Target->Offset))
        break;
      *Target = Piece(Next[1]);
      Changed = true;
    }
  }
  return Changed;
}

/// Remove lines that never run and jumps to the next line.
bool FunctionCode::removeDeadLines() {
  size_t Size = Lines.size();
  BitVector Keep(Size);
  SmallVector<size_t, 16> Worklist(1, 0);
  while (!Worklist.empty()) {
    size_t I = Worklist.pop_back_val();
    if (I >= Size || Keep[I])
      continue;
    Keep.set(I);
    if (const Piece *Target = getLocalTarget(Lines[I]))
      Worklist.push_back(Target->Offset);
    if (!isJump(Lines[I]))
      Worklist.push_back(I + 1);
  }
  for (size_t I = 0; I != Size; ++I)
    if (Keep[I] && isJump(Lines[I]))
      if (const Piece *Target = getLocalTarget(Lines[I]);
          Target && size_t(Target->Offset) == I + 1)
        Keep.reset(I);
  if (Keep.all())
    return false;

  // New number of every line. A removed one stands for the next that is kept.
  SmallVector<unsigned, 128> NewIndex(Size + 1);
  unsigned Next = 0;
  for (size_t I = 0; I != Size; ++I) {
    NewIndex[I] = Next;
    Next += Keep[I];
  }
  NewIndex[Size] = Next;
  std::vector<Line> NewLines;
  for (size_t I = 0; I != Size; ++I) {
    if (!Keep[I])
      continue;
    if (Piece *Target = getLocalTarget(Lines[I]))
      Target->Offset = NewIndex[Target->Offset];
    NewLines.push_back(std::move(Lines[I]));
  }
  Lines = std::move(NewLines);
  return true;
}

//===----------------------------------------------------------------------===//
// Functions
//===----------------------------------------------------------------------===//

bool IC10AsmPrinter::doInitialization(Module &M) {
  Functions.clear();
  Names.reset(TM.getTarget().createMCInstPrinter(TM.getTargetTriple(), 0, MAI,
                                                 *TM.getMCInstrInfo(),
                                                 TM.getMCRegisterInfo()));
  return false;
}

Piece IC10AsmPrinter::globalRef(const GlobalValue *GV, int64_t Offset) {
  if (auto *GA = dyn_cast<GlobalAlias>(GV))
    if (const GlobalObject *GO = GA->getAliaseeObject())
      GV = GO;
  Cur->Refs.insert(GV);
  return Piece(Piece::Global, Offset, GV);
}

Piece IC10AsmPrinter::value(const MachineOperand &MO) {
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    return StringRef(IC10InstPrinter::getRegisterName(MO.getReg()));
  case MachineOperand::MO_Immediate:
    return StringRef(itostr(MO.getImm()));
  case MachineOperand::MO_FPImmediate:
    return StringRef(formatNumber(toDouble(MO.getFPImm()->getValueAPF())));
  case MachineOperand::MO_MachineBasicBlock:
    return Piece(Piece::Block, MO.getMBB()->getNumber());
  case MachineOperand::MO_GlobalAddress:
    return globalRef(MO.getGlobal(), MO.getOffset());
  case MachineOperand::MO_ExternalSymbol: {
    StringRef Name = MO.getSymbolName();
    if (Name == IC10StackStartSymbol)
      return Piece(Piece::StackStart, 0);
    const Module &M = *MF->getFunction().getParent();
    if (const GlobalValue *GV = M.getNamedValue(Name))
      return globalRef(GV, 0);
    MF->getFunction().getContext().emitError(
        "IC10 has no runtime library, but the program needs '" + Name + "'");
    return StringRef("0");
  }
  default:
    reportFatalInternalError("unexpected IC10 operand");
  }
}

void IC10AsmPrinter::addLine(StringRef Op, ArrayRef<Piece> Args) {
  Line L;
  L.push_back(Op);
  L.append(Args.begin(), Args.end());
  Cur->Lines.push_back(std::move(L));
}

void IC10AsmPrinter::emitBranch(const MachineInstr &MI) {
  static constexpr const char *Suffix[] = {"eq", "ne", "lt", "ge", "le", "gt"};
  using namespace IC10::CC;
  const MachineOperand *A = &MI.getOperand(0), *B = &MI.getOperand(1);
  unsigned CC = MI.getOperand(2).getImm() & ~NoNaNs;
  Piece Target = value(MI.getOperand(3));

  // Test the inverse and step over a jump.
  bool Inverted = needsTwoLines(CC);
  if (Inverted) {
    CC = getOpposite(CC);
    Target = Piece(Piece::Skip, 2);
  }

  auto IsZero = [](const MachineOperand &MO) {
    return (MO.isImm() && MO.getImm() == 0) ||
           (MO.isFPImm() && MO.getFPImm()->isZero());
  };
  if (CC == NaN) {
    addLine("bnan", {value(*A), Target});
  } else if (CC == Connected || CC == NotConnected) {
    std::string Port = A->isReg()        ? "d" + value(*A).Str
                       : A->getImm() < 0 ? "db"
                                         : "d" + itostr(A->getImm());
    addLine(CC == Connected ? "bdse" : "bdns", {StringRef(Port), Target});
  } else {
    if (IsZero(*A) && !IsZero(*B)) {
      std::swap(A, B);
      static constexpr unsigned Swapped[] = {EQ, NE, GT, LE, GE, LT};
      CC = Swapped[CC];
    }
    std::string Op = std::string("b") + Suffix[CC];
    if (IsZero(*B))
      addLine(Op + "z", {value(*A), Target});
    else
      addLine(Op, {value(*A), value(*B), Target});
  }
  if (Inverted)
    addLine("j", value(MI.getOperand(3)));
}

void IC10AsmPrinter::emitAsmText(const MachineInstr &MI) {
  LLVMContext &Ctx = MF->getFunction().getContext();
  StringRef Asm = MI.getOperand(InlineAsm::MIOp_AsmString).getSymbolName();

  // The first machine operand of every constraint.
  SmallVector<const MachineOperand *, 8> Operands;
  for (unsigned I = InlineAsm::MIOp_FirstOperand, E = MI.getNumOperands();
       I < E;) {
    if (!MI.getOperand(I).isImm())
      break; // Source location or implicit operands.
    const InlineAsm::Flag F(MI.getOperand(I).getImm());
    if (!F.isClobberKind())
      Operands.push_back(F.getNumOperandRegisters() ? &MI.getOperand(I + 1)
                                                    : nullptr);
    I += 1 + F.getNumOperandRegisters();
  }

  auto Error = [&](const Twine &Msg) {
    const MDNode *Loc = MI.getLocCookieMD();
    Ctx.diagnose(DiagnosticInfoInlineAsm(
        Loc ? mdconst::extract<ConstantInt>(Loc->getOperand(0))->getZExtValue()
            : 0,
        Msg));
  };

  Line L;
  std::string Text;
  auto FlushText = [&] {
    if (!Text.empty())
      L.push_back(StringRef(Text));
    Text.clear();
  };
  auto FlushLine = [&] {
    while (!Text.empty() && isSpace(Text.back()))
      Text.pop_back();
    FlushText();
    if (!L.empty()) {
      // Mark the line as verbatim: its pieces carry their own spaces.
      L.insert(L.begin(), Piece(StringRef()));
      Cur->Lines.push_back(std::move(L));
    }
    L.clear();
  };

  bool Selected = true; // Inside {a|b} only the first variant counts.
  for (size_t I = 0; I < Asm.size(); ++I) {
    char C = Asm[I];
    if (C == '$') {
      if (++I == Asm.size())
        return Error("stray '$' in asm string");
      C = Asm[I];
      if (C == '(')
        continue;
      if (C == '|') {
        Selected = false;
        continue;
      }
      if (C == ')') {
        Selected = true;
        continue;
      }
      if (C == '$') {
        if (Selected)
          Text += '$';
        continue;
      }
      bool Braced = C == '{';
      StringRef Rest = Asm.substr(I + Braced);
      size_t Before = Rest.size();
      unsigned N;
      if (Rest.consumeInteger(10, N) || N >= Operands.size() || !Operands[N])
        return Error("invalid operand in asm string");
      if (Braced) {
        if (!Rest.consume_front("}"))
          return Error("operand modifiers are not supported");
      }
      I += Braced + (Before - Rest.size()) - 1;
      if (Selected) {
        FlushText();
        L.push_back(value(*Operands[N]));
      }
      continue;
    }
    if (!Selected)
      continue;
    if (C == '\n')
      FlushLine();
    else if (C == '\t')
      Text += ' ';
    else if (C != ' ' || !Text.empty() || !L.empty())
      Text += C;
  }
  FlushLine();
}

void IC10AsmPrinter::emitInstr(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case TargetOpcode::INLINEASM:
  case TargetOpcode::INLINEASM_BR:
    return emitAsmText(MI);
  case IC10::BCC:
    return emitBranch(MI);
  case IC10::GET:
    return addLine(
        "get", {value(MI.getOperand(0)), Piece("db"), value(MI.getOperand(1))});
  case IC10::POKE:
    return addLine("poke", {value(MI.getOperand(0)), value(MI.getOperand(2))});
  case IC10::MOVEI:
    if (MI.getOperand(1).isFPImm() && MI.getOperand(1).getFPImm()->isNaN())
      return addLine("div", {value(MI.getOperand(0)), Piece("0"), Piece("0")});
    break;
  case IC10::RET:
    return addLine("j", Piece("ra"));
  case IC10::RETMAIN:
  case IC10::TRAP:
    addLine("yield");
    return addLine("j", Piece(Piece::Skip, -1));
  default:
    break;
  }
  if (MI.isMetaInstruction())
    return;

  MCInst Inst;
  Inst.setOpcode(MI.getOpcode());
  const char *Name = Names->getMnemonic(Inst).first;
  assert(Name && "instruction without a mnemonic");
  SmallVector<Piece, 4> Args;
  for (const MachineOperand &MO : MI.explicit_operands()) {
    // Register uses beyond the declared operands only extend live ranges.
    if (MI.getOperandNo(&MO) >= MI.getDesc().getNumOperands())
      break;
    Args.push_back(value(MO));
  }
  addLine(StringRef(Name).rtrim(), Args);
}

bool IC10AsmPrinter::runOnMachineFunction(MachineFunction &Fn) {
  MF = &Fn;
  Cur = &Functions[&Fn.getFunction()];
  if (isIC10EntryFunction(Fn.getFunction()))
    Cur->StaticFrame = Fn.getFrameInfo().getStackSize();
  for (const MachineBasicBlock &MBB : Fn) {
    Cur->BlockStart[MBB.getNumber()] = Cur->Lines.size();
    for (const MachineInstr &MI : MBB)
      emitInstr(MI);
  }
  Cur->finish();
  return false;
}

//===----------------------------------------------------------------------===//
// Module
//===----------------------------------------------------------------------===//

/// Split an initializer into cells. Every scalar lives in the cell of its
/// first byte.
bool IC10AsmPrinter::flatten(const Constant *C, uint64_t Offset,
                             const DataLayout &DL,
                             SmallVectorImpl<CellInit> &Cells,
                             SetVector<const GlobalValue *> &Refs) {
  Type *Ty = C->getType();
  if (isa<UndefValue>(C))
    return true;

  if (auto *AT = dyn_cast<ArrayType>(Ty)) {
    uint64_t Stride = DL.getTypeAllocSize(AT->getElementType());
    for (uint64_t I = 0, E = AT->getNumElements(); I != E; ++I)
      if (!flatten(C->getAggregateElement(I), Offset + I * Stride, DL, Cells,
                   Refs))
        return false;
    return true;
  }
  if (auto *ST = dyn_cast<StructType>(Ty)) {
    const StructLayout *SL = DL.getStructLayout(ST);
    for (unsigned I = 0, E = ST->getNumElements(); I != E; ++I)
      if (!flatten(C->getAggregateElement(I),
                   Offset + SL->getElementOffset(I).getFixedValue(), DL, Cells,
                   Refs))
        return false;
    return true;
  }

  auto Add = [&](uint64_t Off, StringRef Text) {
    Cells.push_back({Off, Piece(Text), Text == "0"});
  };
  if (auto *CI = dyn_cast<ConstantInt>(C)) {
    const APInt &V = CI->getValue();
    unsigned Bits = V.getBitWidth();
    if (Bits < 32) {
      Add(Offset, utostr(V.getZExtValue()));
      return true;
    }
    APInt Wide = V.zext(alignTo(Bits, 32));
    for (unsigned I = 0; I != Wide.getBitWidth() / 32; ++I)
      Add(Offset + I * 4, itostr(Wide.extractBits(32, I * 32).getSExtValue()));
    return true;
  }
  if (auto *CF = dyn_cast<ConstantFP>(C)) {
    if (CF->isNaN() || Ty->getScalarSizeInBits() > 64)
      return false;
    Add(Offset, formatNumber(toDouble(CF->getValueAPF())));
    return true;
  }
  if (isa<ConstantPointerNull>(C)) {
    Add(Offset, "0");
    return true;
  }
  if (Ty->isPointerTy()) {
    APInt Off(DL.getIndexTypeSizeInBits(Ty), 0);
    const Value *Base = C->stripAndAccumulateConstantOffsets(
        DL, Off, /*AllowNonInbounds=*/true);
    if (auto *GA = dyn_cast<GlobalAlias>(Base))
      Base = GA->getAliaseeObject();
    if (auto *GV = dyn_cast_or_null<GlobalObject>(Base)) {
      // Slots of virtual tables that are never called.
      if (GV->getName() == "__cxa_pure_virtual" ||
          GV->getName() == "__cxa_deleted_virtual") {
        Add(Offset, "0");
        return true;
      }
      Refs.insert(GV);
      Cells.push_back(
          {Offset, Piece(Piece::Global, Off.getSExtValue(), GV), false});
      return true;
    }
  }
  return false;
}

bool IC10AsmPrinter::doFinalization(Module &M) {
  LLVMContext &Ctx = M.getContext();
  const DataLayout &DL = M.getDataLayout();

  const Function *Main = M.getFunction("main");
  bool HasMain = Main && Functions.contains(Main);

  // Everything that the entry function reaches. Without one, as in tests of
  // single functions, everything there is.
  SetVector<const GlobalValue *> Live;
  if (HasMain)
    Live.insert(Main);
  else
    for (auto &[F, Code] : Functions)
      Live.insert(F);
  MapVector<const GlobalVariable *, SmallVector<CellInit, 8>> Vars;
  for (unsigned I = 0; I != Live.size(); ++I) {
    const GlobalValue *GV = Live[I];
    if (auto *F = dyn_cast<Function>(GV)) {
      auto It = Functions.find(F);
      if (It == Functions.end()) {
        Ctx.emitError("undefined function '" + F->getName() +
                      "': IC10 has no linker, so the whole program has to be "
                      "in one module");
        continue;
      }
      Live.insert_range(It->second.Refs);
      continue;
    }
    auto *Var = dyn_cast<GlobalVariable>(GV);
    if (!Var || !Var->hasInitializer()) {
      Ctx.emitError("undefined variable '" + GV->getName() + "'");
      continue;
    }
    SetVector<const GlobalValue *> Refs;
    if (!flatten(Var->getInitializer(), 0, DL, Vars[Var], Refs))
      Ctx.emitError("unsupported initializer of '" + Var->getName() + "'");
    Live.insert_range(Refs);
  }
  if (const GlobalVariable *Ctors = M.getNamedGlobal("llvm.global_ctors");
      Ctors && HasMain && Ctors->hasInitializer() &&
      !Ctors->getInitializer()->isNullValue())
    Ctx.emitError("dynamic initialization of globals is not supported");

  // Stack cells: published values, frame of main, variables, then the call stack.
  DenseMap<const GlobalValue *, uint64_t> Address;
  uint64_t Cell =
      getIC10FirstFreeCell(M) + (HasMain ? Functions[Main].StaticFrame : 0);
  for (auto &[Var, Cells] : Vars) {
    Cell = alignTo(Cell, DL.getPreferredAlign(Var));
    Address[Var] = Cell;
    Cell += DL.getTypeAllocSize(Var->getValueType());
  }
  uint64_t StackStart = Cell;

  // The stack survives a restart, so zeros have to be written as well.
  FunctionCode Prelude;
  Cur = &Prelude;
  unsigned Zeros = 0;
  for (auto &[Var, Cells] : Vars)
    Zeros += count_if(Cells, [](const CellInit &C) { return C.IsZero; });
  if (Zeros > 1)
    addLine("clr", Piece("db"));
  for (auto &[Var, Cells] : Vars)
    for (const CellInit &C : Cells)
      if (!C.IsZero || Zeros == 1)
        addLine("poke", {Piece(Piece::Global, C.Offset, Var), C.Value});

  // Lines.
  SmallVector<std::pair<const Function *, FunctionCode *>, 8> Order;
  Order.push_back({nullptr, &Prelude});
  for (const GlobalValue *GV : Live)
    if (auto *F = dyn_cast<Function>(GV))
      if (auto It = Functions.find(F); It != Functions.end())
        Order.push_back({F, &It->second});

  unsigned NumLines = 0;
  for (auto &[F, Code] : Order) {
    if (F)
      Address[F] = NumLines;
    NumLines += Code->Lines.size();
  }

  std::string Out;
  unsigned TooLong = 0, LineNo = 0;
  raw_string_ostream OS(Out);
  for (auto &[F, Code] : Order) {
    unsigned Base = LineNo;
    for (const Line &L : Code->Lines) {
      std::string Text;
      raw_string_ostream LS(Text);
      bool Verbatim = L.front().Kind == Piece::Text && L.front().Str.empty();
      for (const Piece &P : L) {
        if (!Verbatim && &P != &L.front())
          LS << ' ';
        switch (P.Kind) {
        case Piece::Text:
          LS << P.Str;
          break;
        case Piece::Local:
          LS << Base + P.Offset;
          break;
        case Piece::Block:
        case Piece::Skip:
          llvm_unreachable("resolved in FunctionCode::finish");
        case Piece::Global:
          LS << int64_t(Address.lookup(P.GV)) + P.Offset;
          break;
        case Piece::StackStart:
          LS << StackStart;
          break;
        }
      }
      TooLong += Text.size() > MaxColumns;
      OS << Text << '\n';
      ++LineNo;
    }
  }

  auto Warn = [&](const Twine &Msg) {
    Ctx.diagnose(DiagnosticInfoGeneric(Msg, DS_Warning));
  };
  if (HasMain) {
    // The editor counts a line break as two characters.
    size_t Bytes = Out.size() + NumLines;
    if (NumLines > MaxLines)
      Warn("the program takes " + Twine(NumLines) + " lines, the chip holds " +
           Twine(MaxLines));
    if (Bytes > MaxBytes)
      Warn("the program takes " + Twine(Bytes) + " bytes, the chip holds " +
           Twine(MaxBytes));
    if (TooLong)
      Warn(Twine(TooLong) + " lines are longer than " + Twine(MaxColumns) +
           " characters");
    if (StackStart > IC10StackCells)
      Warn("static data takes " + Twine(StackStart) +
           " stack cells, the chip has " + Twine(IC10StackCells));
  }

  if (!Out.empty())
    OutStreamer->emitRawText(Out);
  OutStreamer->finish();
  OutStreamer->reset();
  Functions.clear();
  Cur = nullptr;
  return false;
}
