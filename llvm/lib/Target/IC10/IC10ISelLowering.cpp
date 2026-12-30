//===-- IC10ISelLowering.cpp - IC10 DAG lowering -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10ISelLowering.h"
#include "IC10.h"
#include "IC10SelectionDAGInfo.h"
#include "IC10Subtarget.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/IR/DiagnosticInfo.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/KnownBits.h"
#include <cmath>

using namespace llvm;

#define DEBUG_TYPE "ic10-lower"

static cl::opt<bool> FastMinMax(
    "ic10-fast-minmax", cl::Hidden,
    cl::desc("Use min and max even if the result differs for NaN, or in the "
             "sign of zero"));

#define GET_CALLING_CONV_IMPL
#include "IC10GenCallingConv.inc"

IC10TargetLowering::IC10TargetLowering(const TargetMachine &TM,
                                       const IC10Subtarget &STI)
    : TargetLowering(TM, STI), STI(STI) {
  addRegisterClass(MVT::i32, &IC10::GPRRegClass);
  addRegisterClass(MVT::f32, &IC10::GPRRegClass);
  addRegisterClass(MVT::f64, &IC10::GPRRegClass);
  computeRegisterProperties(STI.getRegisterInfo());

  setStackPointerRegisterToSaveRestore(IC10::SP);
  setBooleanContents(ZeroOrOneBooleanContent);
  setSchedulingPreference(Sched::RegPressure);
  setMaxAtomicSizeInBitsSupported(0);

  // Integer arithmetic in terms of doubles.
  setOperationAction({ISD::ADD, ISD::SUB, ISD::MUL, ISD::SDIV, ISD::UDIV,
                      ISD::SREM, ISD::UREM, ISD::SHL, ISD::SRL, ISD::SETCC,
                      ISD::SIGN_EXTEND_INREG, ISD::UINT_TO_FP, ISD::FP_TO_UINT},
                     MVT::i32, Custom);
  setOperationAction(ISD::SIGN_EXTEND_INREG, {MVT::i1, MVT::i8, MVT::i16},
                     Custom);
  setOperationAction({ISD::SMIN, ISD::SMAX, ISD::ABS, ISD::PTRADD}, MVT::i32,
                     Legal);
  setOperationAction({ISD::SDIVREM, ISD::UDIVREM, ISD::MULHS, ISD::MULHU,
                      ISD::SMUL_LOHI, ISD::UMUL_LOHI, ISD::SHL_PARTS,
                      ISD::SRL_PARTS, ISD::SRA_PARTS, ISD::ROTL, ISD::ROTR,
                      ISD::BSWAP, ISD::CTPOP, ISD::CTLZ, ISD::CTTZ, ISD::UMIN,
                      ISD::UMAX, ISD::SELECT_CC, ISD::DYNAMIC_STACKALLOC},
                     MVT::i32, Expand);
  setOperationAction({ISD::GlobalAddress, ISD::BR_CC}, MVT::i32, Custom);
  setOperationAction({ISD::BR_JT, ISD::BRIND, ISD::STACKSAVE, ISD::STACKRESTORE,
                      ISD::VASTART, ISD::VAARG, ISD::VACOPY, ISD::VAEND},
                     MVT::Other, Expand);
  setOperationAction({ISD::TRAP, ISD::BRCOND}, MVT::Other, Legal);

  for (MVT VT : {MVT::f32, MVT::f64}) {
    setOperationAction(
        {ISD::FPOW,   ISD::FATAN2,     ISD::FMINIMUM, ISD::FMAXIMUM,
         ISD::FEXP,   ISD::FLOG,       ISD::FFLOOR,   ISD::FCEIL,
         ISD::FTRUNC, ISD::FROUNDEVEN, ISD::FRINT,    ISD::FNEARBYINT,
         ISD::FSIN,   ISD::FCOS,       ISD::FTAN,     ISD::FASIN,
         ISD::FACOS,  ISD::FATAN,      ISD::FSQRT,    ISD::ConstantFP},
        VT, Legal);
    setOperationAction({ISD::FREM, ISD::FCOPYSIGN, ISD::FROUND, ISD::FMINNUM,
                        ISD::FMAXNUM, ISD::FMINIMUMNUM, ISD::FMAXIMUMNUM,
                        ISD::FEXP2, ISD::FEXP10, ISD::FLOG2, ISD::FLOG10,
                        ISD::FPOWI, ISD::FLDEXP, ISD::BR_CC, ISD::BITCAST,
                        ISD::IS_FPCLASS},
                       VT, Custom);
    setOperationAction({ISD::SELECT_CC, ISD::FMA, ISD::FSINCOS}, VT, Expand);
  }

  setOperationAction(
      {ISD::SINT_TO_FP, ISD::UINT_TO_FP, ISD::FP_TO_SINT, ISD::FP_TO_UINT},
      MVT::i64, Custom);

  // Bits of a double are out of reach.
  setOperationAction(ISD::BITCAST, {MVT::i32, MVT::i64}, Custom);

  for (MVT VT : MVT::integer_valuetypes()) {
    setLoadExtAction({ISD::EXTLOAD, ISD::ZEXTLOAD, ISD::SEXTLOAD}, VT, MVT::i1,
                     Promote);
    setLoadExtAction(ISD::SEXTLOAD, VT, {MVT::i8, MVT::i16}, Expand);
  }
  setLoadExtAction(ISD::EXTLOAD, MVT::f64, MVT::f32, Expand);
  setTruncStoreAction(MVT::f64, MVT::f32, Expand);

  setTargetDAGCombine({ISD::SINT_TO_FP, ISD::AND, ISD::STORE, ISD::SELECT,
                       ISD::TRUNCATE, ISD::SMIN, ISD::SMAX, ISD::FMINIMUM,
                       ISD::FMAXIMUM});

  // Never fall back to a jump table: it has nowhere to live.
  setMinimumJumpTableEntries(UINT_MAX);
  // The generic expansion copies integers and so loses cells in between.
  // IC10SelectionDAGInfo takes care of these.
  MaxStoresPerMemcpy = MaxStoresPerMemcpyOptSize = 0;
  MaxStoresPerMemmove = MaxStoresPerMemmoveOptSize = 0;
  MaxStoresPerMemset = MaxStoresPerMemsetOptSize = 0;
}

bool IC10TargetLowering::isLegalAddressingMode(const DataLayout &DL,
                                               const AddrMode &AM, Type *Ty,
                                               unsigned AS,
                                               Instruction *I) const {
  // A register or a number, and nothing in between.
  if (AM.Scale > 1 || AM.ScalableOffset)
    return false;
  unsigned Regs = AM.HasBaseReg + (AM.Scale == 1);
  return AM.BaseGV || AM.BaseOffs ? Regs == 0 : Regs <= 1;
}

static void diagnoseUnsupported(SelectionDAG &DAG, const SDLoc &DL,
                                const Twine &Msg) {
  DAG.getContext()->diagnose(DiagnosticInfoUnsupported(
      DAG.getMachineFunction().getFunction(), Msg, DL.getDebugLoc()));
}

//===----------------------------------------------------------------------===//
// Integers in doubles
//===----------------------------------------------------------------------===//

namespace {
/// Builds double arithmetic on values that are known to be integers.
struct IntBuilder {
  SelectionDAG &DAG;
  SDLoc DL;
  // Below 2^53 the operations are exact, hence associative.
  SDNodeFlags Flags;

  IntBuilder(SelectionDAG &DAG, const SDLoc &DL) : DAG(DAG), DL(DL) {
    Flags.setAllowReassociation(true);
    Flags.setNoSignedZeros(true);
    Flags.setNoNaNs(true);
    Flags.setNoInfs(true);
  }

  SDValue num(double V) { return DAG.getConstantFP(V, DL, MVT::f64); }
  SDValue op(unsigned Opc, SDValue A, SDValue B) {
    return DAG.getNode(Opc, DL, MVT::f64, A, B, Flags);
  }
  SDValue trunc(SDValue A) {
    return DAG.getNode(ISD::FTRUNC, DL, MVT::f64, A, Flags);
  }
  SDValue toInt(SDValue F) {
    return DAG.getNode(IC10ISD::F2I, DL, MVT::i32, F);
  }

  SDValue fromSigned(SDValue I) {
    return DAG.getNode(ISD::SINT_TO_FP, DL, MVT::f64, I);
  }
  SDValue fromUnsigned(SDValue I) {
    if (DAG.SignBitIsZero(I))
      return fromSigned(I);
    if (auto *C = dyn_cast<ConstantSDNode>(I))
      return num(double(C->getZExtValue()));
    return op(IC10ISD::MOD, fromSigned(I), num(0x1p32));
  }

  /// Sign-extend the low Bits bits of an integer below 2^53 in magnitude.
  SDValue wrap(SDValue F, unsigned Bits = 32) {
    double Half = std::ldexp(1.0, Bits - 1);
    SDValue Biased = op(ISD::FADD, F, num(Half));
    SDValue Mod = op(IC10ISD::MOD, Biased, num(2 * Half));
    return op(ISD::FSUB, Mod, num(Half));
  }
  SDValue wrapToInt(SDValue F) { return toInt(wrap(F)); }
};
} // namespace

//===----------------------------------------------------------------------===//
// Dropping wraps
//===----------------------------------------------------------------------===//

/// Bits needed for the magnitude of a signed value.
static unsigned magnitudeBits(const SelectionDAG &DAG, SDValue V,
                              unsigned Depth = 0) {
  unsigned Bits = 33 - DAG.ComputeNumSignBits(V, Depth);
  // Not covered by the generic analysis, which cares for two's complement.
  if (V.getOpcode() == ISD::SREM)
    if (auto *C = dyn_cast<ConstantSDNode>(V.getOperand(1)))
      Bits = std::min(Bits, C->getAPIntValue().abs().getActiveBits());
  return Bits;
}

/// Bits needed for the magnitude of a double that holds an integer, or a large
/// number if that is not known.
static unsigned integerBits(const SelectionDAG &DAG, SDValue F,
                            unsigned Depth = 0) {
  constexpr unsigned Unknown = 1000;
  if (Depth > 6)
    return Unknown;
  if (auto *C = dyn_cast<ConstantFPSDNode>(F)) {
    APFloat V = abs(C->getValueAPF());
    return V.isInteger() ? unsigned(std::max(ilogb(V) + 1, 0)) : Unknown;
  }
  switch (F.getOpcode()) {
  case ISD::SINT_TO_FP:
    return F.getOperand(0).getValueType() == MVT::i32
               ? magnitudeBits(DAG, F.getOperand(0), Depth + 1)
               : Unknown;
  case ISD::FTRUNC: {
    // A quotient of integers.
    SDValue Q = F.getOperand(0);
    if (Q.getOpcode() != ISD::FDIV)
      return integerBits(DAG, Q, Depth + 1);
    auto *C = dyn_cast<ConstantFPSDNode>(Q.getOperand(1));
    int Log = C ? ilogb(C->getValueAPF()) : 0;
    unsigned Bits = integerBits(DAG, Q.getOperand(0), Depth + 1);
    return Bits < Unknown ? std::max(int(Bits) - std::max(Log, 0), 0) : Bits;
  }
  case ISD::FSUB: {
    // x - trunc(x / c) * c is a remainder.
    SDValue P = F.getOperand(1);
    if (P.getOpcode() == ISD::FMUL &&
        P.getOperand(0).getOpcode() == ISD::FTRUNC) {
      SDValue Q = P.getOperand(0).getOperand(0);
      if (Q.getOpcode() == ISD::FDIV && Q.getOperand(0) == F.getOperand(0) &&
          Q.getOperand(1) == P.getOperand(1))
        return std::min(integerBits(DAG, Q.getOperand(0), Depth + 1),
                        integerBits(DAG, Q.getOperand(1), Depth + 1));
    }
    [[fallthrough]];
  }
  case ISD::FADD:
    return std::max(integerBits(DAG, F.getOperand(0), Depth + 1),
                    integerBits(DAG, F.getOperand(1), Depth + 1)) +
           1;
  case ISD::FMUL:
    return integerBits(DAG, F.getOperand(0), Depth + 1) +
           integerBits(DAG, F.getOperand(1), Depth + 1);
  case IC10ISD::MOD:
    if (integerBits(DAG, F.getOperand(0), Depth + 1) >= Unknown)
      return Unknown;
    return integerBits(DAG, F.getOperand(1), Depth + 1);
  default:
    return Unknown;
  }
}

/// An expression that equals F modulo 2^32 and does without the wraps inside
/// of F, or F itself.
static SDValue stripWraps(SelectionDAG &DAG, SDValue F, unsigned Depth = 0) {
  if (Depth > 4)
    return F;
  if (F.getOpcode() == IC10ISD::MOD) {
    // x mod 2^n for n >= 32.
    auto *C = dyn_cast<ConstantFPSDNode>(F.getOperand(1));
    if (!C || C->getValueAPF().getExactLog2() < 32)
      return F;
    return stripWraps(DAG, F.getOperand(0), Depth + 1);
  }
  if ((F.getOpcode() != ISD::FADD && F.getOpcode() != ISD::FSUB) ||
      !F->getFlags().hasAllowReassociation())
    return F;
  SDValue L = stripWraps(DAG, F.getOperand(0), Depth + 1);
  SDValue R = stripWraps(DAG, F.getOperand(1), Depth + 1);
  if (L == F.getOperand(0) && R == F.getOperand(1))
    return F;
  return DAG.getNode(F.getOpcode(), SDLoc(F), MVT::f64, L, R, F->getFlags());
}

// What integerBits knows about F2I. Values above 32 bits occur there: only
// their low bits are used then.
void IC10TargetLowering::computeKnownBitsForTargetNode(
    const SDValue Op, KnownBits &Known, const APInt &DemandedElts,
    const SelectionDAG &DAG, unsigned Depth) const {
  Known.resetAll();
  if (Op.getOpcode() != IC10ISD::F2I ||
      Op.getOperand(0).getOpcode() != IC10ISD::MOD)
    return;
  unsigned Bits = integerBits(DAG, Op.getOperand(0), Depth);
  if (Bits < 32)
    Known.Zero.setBitsFrom(Bits);
}

unsigned IC10TargetLowering::ComputeNumSignBitsForTargetNode(
    SDValue Op, const APInt &DemandedElts, const SelectionDAG &DAG,
    unsigned Depth) const {
  if (Op.getOpcode() != IC10ISD::F2I)
    return 1;
  unsigned Bits = integerBits(DAG, Op.getOperand(0), Depth);
  return Bits < 32 ? 32 - Bits : 1;
}

/// Whether V is 0 or 1.
static bool isBool(const SelectionDAG &DAG, SDValue V) {
  return DAG.computeKnownBits(V).countMaxActiveBits() <= 1;
}

/// The truth value whose negation V is, if it is cheaper to compute.
static SDValue getNegated(SDValue V, SelectionDAG &DAG) {
  if (!V.hasOneUse())
    return SDValue();
  if (V.getOpcode() == ISD::XOR && isOneConstant(V.getOperand(1)) &&
      isBool(DAG, V.getOperand(0)))
    return V.getOperand(0);
  // `a < b or unordered` is !(a >= b): the chip has ordered comparisons only.
  if (V.getOpcode() != ISD::SETCC || V->getFlags().hasNoNaNs())
    return SDValue();
  SDValue L = V.getOperand(0), R = V.getOperand(1);
  EVT VT = L.getValueType();
  ISD::CondCode CC = cast<CondCodeSDNode>(V.getOperand(2))->get();
  if (!VT.isFloatingPoint() ||
      !is_contained({ISD::SETULT, ISD::SETULE, ISD::SETUGT, ISD::SETUGE}, CC) ||
      (DAG.isKnownNeverNaN(L) && DAG.isKnownNeverNaN(R)))
    return SDValue();
  return DAG.getSetCC(SDLoc(V), MVT::i32, L, R, ISD::getSetCCInverse(CC, VT));
}

/// !c & x takes two lines for truth values, c ? 0 : x takes one.
static SDValue combineAndNot(SDNode *N, SelectionDAG &DAG) {
  if (N->getValueType(0) != MVT::i32)
    return SDValue();
  for (unsigned I : {0, 1}) {
    SDValue X = N->getOperand(1 - I);
    if (isa<ConstantSDNode>(X) || !isBool(DAG, X))
      continue;
    if (SDValue C = getNegated(N->getOperand(I), DAG))
      return DAG.getSelect(SDLoc(N), MVT::i32, C,
                           DAG.getConstant(0, SDLoc(N), MVT::i32), X);
  }
  return SDValue();
}

static bool isNonZeroConstant(SDValue V) {
  auto *C = dyn_cast<ConstantFPSDNode>(V);
  return C && !C->isZero();
}

/// a < b ? a : b and the like take two lines, `min` takes one. But it gives NaN
/// if either of them is NaN, while the comparison is then false.
static SDValue combineSelectToMinMax(SDNode *N, SelectionDAG &DAG) {
  SDValue Cond = N->getOperand(0), T = N->getOperand(1), F = N->getOperand(2);
  EVT VT = N->getValueType(0);
  if (!VT.isFloatingPoint() || Cond.getOpcode() != ISD::SETCC)
    return SDValue();
  SDValue L = Cond.getOperand(0), R = Cond.getOperand(1);
  ISD::CondCode CC = cast<CondCodeSDNode>(Cond.getOperand(2))->get();
  if (L == F && R == T) {
    std::swap(L, R);
    CC = ISD::getSetCCSwappedOperands(CC);
  }
  if (L != T || R != F)
    return SDValue();

  bool IsMin, OnNaN; // The result of the comparison with NaN.
  switch (CC) {
  case ISD::SETLT:
  case ISD::SETLE:
  case ISD::SETOLT:
  case ISD::SETOLE:
    IsMin = true, OnNaN = false;
    break;
  case ISD::SETGT:
  case ISD::SETGE:
  case ISD::SETOGT:
  case ISD::SETOGE:
    IsMin = false, OnNaN = false;
    break;
  case ISD::SETULT:
  case ISD::SETULE:
    IsMin = true, OnNaN = true;
    break;
  case ISD::SETUGT:
  case ISD::SETUGE:
    IsMin = false, OnNaN = true;
    break;
  default:
    return SDValue();
  }
  SDNodeFlags Flags = N->getFlags();
  // The value that is not selected must not be the only NaN.
  bool NoNaNs = FastMinMax || Flags.hasNoNaNs() ||
                Cond->getFlags().hasNoNaNs() || CC >= ISD::SETFALSE2 ||
                DAG.isKnownNeverNaN(OnNaN ? F : T);
  // 0 and -0 are equal, so the comparison does not choose the right one.
  bool NoZeros = FastMinMax || Flags.hasNoSignedZeros() ||
                 isNonZeroConstant(T) || isNonZeroConstant(F);
  if (!NoNaNs || !NoZeros)
    return SDValue();
  Flags.setNoSignedZeros(true);
  return DAG.getNode(IsMin ? ISD::FMINIMUM : ISD::FMAXIMUM, SDLoc(N), VT, T, F,
                     Flags);
}

/// x < low ? low : min(x, high) is max(min(x, high), low) if low is not above
/// high, and the same for the other limit. combineClamp does the rest.
static SDValue combineSelectOfLimit(SDNode *N, SelectionDAG &DAG) {
  SDValue Cond = N->getOperand(0), T = N->getOperand(1), F = N->getOperand(2);
  EVT VT = N->getValueType(0);
  if (!VT.isFloatingPoint() || Cond.getOpcode() != ISD::SETCC)
    return SDValue();
  SDValue X = Cond.getOperand(0), Limit = Cond.getOperand(1);
  ISD::CondCode CC = cast<CondCodeSDNode>(Cond.getOperand(2))->get();
  if (T != Limit) { // The condition for the limit, not for the rest.
    std::swap(T, F);
    CC = ISD::getSetCCInverse(CC, X.getValueType());
  }
  auto *C = dyn_cast<ConstantFPSDNode>(Limit);
  if (T != Limit || !C || C->isNaN() || !F.hasOneUse())
    return SDValue();

  bool IsLow = is_contained({ISD::SETLT, ISD::SETLE, ISD::SETOLT, ISD::SETOLE,
                             ISD::SETULT, ISD::SETULE},
                            CC);
  if (!IsLow && !is_contained({ISD::SETGT, ISD::SETGE, ISD::SETOGT, ISD::SETOGE,
                               ISD::SETUGT, ISD::SETUGE},
                              CC))
    return SDValue();
  if (F.getOpcode() != (IsLow ? ISD::FMINIMUM : ISD::FMAXIMUM))
    return SDValue();
  SDValue A = F.getOperand(0), B = F.getOperand(1);
  if (A != X)
    std::swap(A, B);
  auto *Other = dyn_cast<ConstantFPSDNode>(B);
  if (A != X || !Other || Other->isNaN() ||
      (IsLow ? C->getValueAPF() > Other->getValueAPF()
             : C->getValueAPF() < Other->getValueAPF()))
    return SDValue();

  SDNodeFlags Flags = N->getFlags();
  bool LimitForNaN =
      is_contained({ISD::SETULT, ISD::SETULE, ISD::SETUGT, ISD::SETUGE}, CC);
  if (LimitForNaN && !FastMinMax && !Flags.hasNoNaNs() &&
      !Cond->getFlags().hasNoNaNs() && !DAG.isKnownNeverNaN(X))
    return SDValue();
  if (C->isZero() && !FastMinMax && !Flags.hasNoSignedZeros())
    return SDValue();
  Flags.setNoSignedZeros(true);
  return DAG.getNode(IsLow ? ISD::FMAXIMUM : ISD::FMINIMUM, SDLoc(N), VT, F, T,
                     Flags);
}

/// min(max(x, low), high) for constants. The order does not matter if low is
/// not above high, and a NaN stays in both cases.
static SDValue combineClamp(SDNode *N, SelectionDAG &DAG) {
  unsigned Opc = N->getOpcode(), Inner;
  switch (Opc) {
  case ISD::SMIN:
    Inner = ISD::SMAX;
    break;
  case ISD::SMAX:
    Inner = ISD::SMIN;
    break;
  case ISD::FMINIMUM:
    Inner = ISD::FMAXIMUM;
    break;
  default:
    Inner = ISD::FMINIMUM;
    break;
  }
  EVT VT = N->getValueType(0);
  SDValue M = N->getOperand(0), Low = N->getOperand(1);
  if (M.getOpcode() != Inner)
    std::swap(M, Low);
  if (M.getOpcode() != Inner || !M.hasOneUse())
    return SDValue();
  SDValue X = M.getOperand(0), High = M.getOperand(1);
  if (isa<ConstantSDNode, ConstantFPSDNode>(X))
    std::swap(X, High);
  if (Opc == ISD::SMIN || Opc == ISD::FMINIMUM)
    std::swap(Low, High);

  if (VT == MVT::i32) {
    auto *L = dyn_cast<ConstantSDNode>(Low),
         *H = dyn_cast<ConstantSDNode>(High);
    if (!L || !H || L->getSExtValue() > H->getSExtValue())
      return SDValue();
  } else {
    auto *L = dyn_cast<ConstantFPSDNode>(Low);
    auto *H = dyn_cast<ConstantFPSDNode>(High);
    if (!L || !H || L->isNaN() || H->isNaN() ||
        L->getValueAPF() > H->getValueAPF())
      return SDValue();
    // The game may return -0 for a limit of 0.
    auto IgnoresZeroSign = [](SDValue Limit, SDNode *Node) {
      return isNonZeroConstant(Limit) || Node->getFlags().hasNoSignedZeros();
    };
    bool OuterIsLow = Opc == ISD::FMAXIMUM;
    if (!IgnoresZeroSign(OuterIsLow ? Low : High, N) ||
        !IgnoresZeroSign(OuterIsLow ? High : Low, M.getNode()))
      return SDValue();
  }
  return DAG.getNode(IC10ISD::CLAMP, SDLoc(N), VT, X, Low, High);
}

SDValue IC10TargetLowering::PerformDAGCombine(SDNode *N,
                                              DAGCombinerInfo &DCI) const {
  SelectionDAG &DAG = DCI.DAG;
  // The largest magnitude for which sums are exact, with room for one more.
  constexpr unsigned MaxBits = 51;
  auto stripInt = [&](SDValue X) {
    if (X.getOpcode() != IC10ISD::F2I)
      return SDValue();
    SDValue F = X.getOperand(0), Stripped = stripWraps(DAG, F);
    if (Stripped == F || integerBits(DAG, Stripped) > MaxBits)
      return SDValue();
    return DAG.getNode(IC10ISD::F2I, SDLoc(X), MVT::i32, Stripped);
  };
  switch (N->getOpcode()) {
  case ISD::SINT_TO_FP:
    if (N->getOperand(0).getOpcode() == IC10ISD::F2I &&
        N->getValueType(0) == MVT::f64)
      return N->getOperand(0).getOperand(0);
    return SDValue();
  case IC10ISD::F2I:
    if (N->getOperand(0).getOpcode() == ISD::SINT_TO_FP &&
        N->getOperand(0).getOperand(0).getValueType() == MVT::i32)
      return N->getOperand(0).getOperand(0);
    return SDValue();
  case IC10ISD::MOD: {
    // (wrap(x) + y) mod 2^n is (x + y) mod 2^n for n <= 32.
    auto *C = dyn_cast<ConstantFPSDNode>(N->getOperand(1));
    if (!C)
      return SDValue();
    int Log = C->getValueAPF().getExactLog2();
    if (Log < 0 || Log > 32)
      return SDValue();
    SDValue X = N->getOperand(0), Stripped = stripWraps(DAG, X);
    if (Stripped == X || integerBits(DAG, Stripped) > MaxBits)
      return SDValue();
    return DAG.getNode(IC10ISD::MOD, SDLoc(N), MVT::f64, Stripped,
                       N->getOperand(1), N->getFlags());
  }
  case ISD::TRUNCATE: {
    // See IC10WidenBooleans.
    SDValue X = N->getOperand(0);
    if (N->getValueType(0) != MVT::i1 || X.getValueType() != MVT::i32 ||
        X.getOpcode() != ISD::CopyFromReg || !N->getFlags().hasNoUnsignedWrap())
      return SDValue();
    SDLoc DL(N);
    X = DAG.getNode(ISD::AssertZext, DL, MVT::i32, X,
                    DAG.getValueType(MVT::i1));
    return DAG.getNode(ISD::TRUNCATE, DL, MVT::i1, X);
  }
  case ISD::SMIN:
  case ISD::SMAX:
  case ISD::FMINIMUM:
  case ISD::FMAXIMUM:
    return combineClamp(N, DAG);
  case ISD::SELECT: {
    if (SDValue V = combineSelectToMinMax(N, DAG))
      return V;
    if (SDValue V = combineSelectOfLimit(N, DAG))
      return V;
    // The condition is the result already.
    SDValue Cond = N->getOperand(0);
    auto *T = dyn_cast<ConstantFPSDNode>(N->getOperand(1));
    auto *F = dyn_cast<ConstantFPSDNode>(N->getOperand(2));
    if (!T || !F || !T->isExactlyValue(1.0) || !F->isPosZero() ||
        Cond.getValueType() != MVT::i32 || !isBool(DAG, Cond))
      return SDValue();
    return DAG.getNode(ISD::SINT_TO_FP, SDLoc(N), N->getValueType(0), Cond);
  }
  // The low bits of a wrapped value are those of the original.
  case ISD::AND: {
    if (SDValue V = combineAndNot(N, DAG))
      return V;
    auto *C = dyn_cast<ConstantSDNode>(N->getOperand(1));
    if (!C || C->getAPIntValue().isNegative())
      return SDValue();
    if (SDValue X = stripInt(N->getOperand(0)))
      return DAG.getNode(ISD::AND, SDLoc(N), MVT::i32, X, N->getOperand(1));
    return SDValue();
  }
  case ISD::STORE: {
    auto *ST = cast<StoreSDNode>(N);
    if (!ST->isTruncatingStore() || ST->isIndexed())
      return SDValue();
    if (SDValue X = stripInt(ST->getValue()))
      return DAG.getTruncStore(ST->getChain(), SDLoc(N), X, ST->getBasePtr(),
                               ST->getMemoryVT(), ST->getMemOperand());
    return SDValue();
  }
  default:
    return SDValue();
  }
}

static SDValue lowerAddSub(SDValue Op, SelectionDAG &DAG) {
  IntBuilder B(DAG, SDLoc(Op));
  SDValue L = Op.getOperand(0), R = Op.getOperand(1);
  bool IsAdd = Op.getOpcode() == ISD::ADD;
  bool NoWrap = Op->getFlags().hasNoSignedWrap() ||
                (IsAdd ? DAG.computeOverflowForSignedAdd(L, R)
                       : DAG.computeOverflowForSignedSub(L, R)) ==
                    SelectionDAG::OFK_Never;
  SDValue F =
      B.op(IsAdd ? ISD::FADD : ISD::FSUB, B.fromSigned(L), B.fromSigned(R));
  return NoWrap ? B.toInt(F) : B.wrapToInt(F);
}

static SDValue lowerMul(SDValue Op, SelectionDAG &DAG) {
  IntBuilder B(DAG, SDLoc(Op));
  SDValue L = Op.getOperand(0), R = Op.getOperand(1);
  SDValue FL = B.fromSigned(L), FR = B.fromSigned(R);
  unsigned Bits = magnitudeBits(DAG, L) + magnitudeBits(DAG, R);
  if (Op->getFlags().hasNoSignedWrap() || Bits <= 31)
    return B.toInt(B.op(ISD::FMUL, FL, FR));
  if (Bits <= 52)
    return B.wrapToInt(B.op(ISD::FMUL, FL, FR));

  // L * R = L * Hi * 2^16 + L * Lo, reduced early so that it stays exact.
  SDLoc DL(Op);
  SDValue Lo = B.fromSigned(DAG.getNode(ISD::AND, DL, MVT::i32, R,
                                        DAG.getConstant(0xffff, DL, MVT::i32)));
  SDValue Hi = B.fromSigned(DAG.getNode(ISD::SRA, DL, MVT::i32, R,
                                        DAG.getConstant(16, DL, MVT::i32)));
  SDValue High = B.op(IC10ISD::MOD, B.op(ISD::FMUL, FL, Hi), B.num(0x1p16));
  High = B.op(ISD::FMUL, High, B.num(0x1p16));
  return B.wrapToInt(B.op(ISD::FADD, High, B.op(ISD::FMUL, FL, Lo)));
}

static SDValue lowerDivRem(SDValue Op, SelectionDAG &DAG) {
  IntBuilder B(DAG, SDLoc(Op));
  SDValue L = Op.getOperand(0), R = Op.getOperand(1);
  bool LPos = DAG.SignBitIsZero(L), RPos = DAG.SignBitIsZero(R);
  switch (Op.getOpcode()) {
  case ISD::SDIV:
    // The quotient of two 32-bit integers never rounds up to an integer.
    return B.toInt(B.trunc(B.op(ISD::FDIV, B.fromSigned(L), B.fromSigned(R))));
  case ISD::UDIV: {
    SDValue Q = B.trunc(B.op(ISD::FDIV, B.fromUnsigned(L), B.fromUnsigned(R)));
    auto *C = dyn_cast<ConstantSDNode>(R);
    return LPos || (C && C->getZExtValue() > 1) ? B.toInt(Q) : B.wrapToInt(Q);
  }
  case ISD::UREM: {
    SDValue M = B.op(IC10ISD::MOD, B.fromUnsigned(L), B.fromUnsigned(R));
    return LPos || RPos ? B.toInt(M) : B.wrapToInt(M);
  }
  case ISD::SREM: {
    SDValue FL = B.fromSigned(L), FR = B.fromSigned(R);
    if (LPos && RPos)
      return B.toInt(B.op(IC10ISD::MOD, FL, FR));
    // `mod` is never negative while % takes the sign of the dividend.
    SDValue Q = B.trunc(B.op(ISD::FDIV, FL, FR));
    return B.toInt(B.op(ISD::FSUB, FL, B.op(ISD::FMUL, Q, FR)));
  }
  }
  llvm_unreachable("not a division");
}

static SDValue lowerShift(SDValue Op, SelectionDAG &DAG) {
  IntBuilder B(DAG, SDLoc(Op));
  SDValue X = Op.getOperand(0), N = Op.getOperand(1);
  auto *C = dyn_cast<ConstantSDNode>(N);
  SDValue FN = B.fromSigned(N);

  if (Op.getOpcode() == ISD::SRL) {
    SDValue R = B.op(IC10ISD::SRL, B.fromUnsigned(X), FN);
    // Shifting by zero keeps bit 31, which makes the value negative.
    return DAG.SignBitIsZero(X) || (C && !C->isZero()) ? B.toInt(R)
                                                       : B.wrapToInt(R);
  }

  SDValue FX = B.fromSigned(X);
  if (C) {
    unsigned Amt = C->getZExtValue();
    SDValue Scale = B.num(std::ldexp(1.0, Amt));
    if (Op->getFlags().hasNoSignedWrap() || DAG.ComputeNumSignBits(X) > Amt)
      return B.toInt(B.op(ISD::FMUL, FX, Scale));
    if (magnitudeBits(DAG, X) + Amt <= 52)
      return B.wrapToInt(B.op(ISD::FMUL, FX, Scale));
    // Drop the bits that fall off first.
    SDValue Low = B.wrap(FX, 32 - Amt);
    return B.toInt(B.op(ISD::FMUL, Low, Scale));
  }
  if (Op->getFlags().hasNoSignedWrap())
    return B.toInt(B.op(IC10ISD::SLL, FX, FN));
  SDValue Scale = B.op(IC10ISD::SLL, B.num(1), FN);
  SDValue Low = B.op(IC10ISD::MOD, FX, B.op(ISD::FDIV, B.num(0x1p32), Scale));
  return B.wrapToInt(B.op(ISD::FMUL, Low, Scale));
}

static SDValue lowerSetCC(SDValue Op, SelectionDAG &DAG) {
  SDValue L = Op.getOperand(0), R = Op.getOperand(1);
  ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(2))->get();
  if (L.getValueType() != MVT::i32 || !ISD::isUnsignedIntSetCC(CC))
    return Op;
  // Compare the zero-extended values, which a double holds exactly.
  IntBuilder B(DAG, SDLoc(Op));
  ISD::CondCode Ordered;
  switch (CC) {
  case ISD::SETULT:
    Ordered = ISD::SETLT;
    break;
  case ISD::SETULE:
    Ordered = ISD::SETLE;
    break;
  case ISD::SETUGT:
    Ordered = ISD::SETGT;
    break;
  default:
    Ordered = ISD::SETGE;
    break;
  }
  return DAG.getSetCC(SDLoc(Op), MVT::i32, B.fromUnsigned(L), B.fromUnsigned(R),
                      Ordered);
}

//===----------------------------------------------------------------------===//
// Branches
//===----------------------------------------------------------------------===//

static SDValue lowerBrCC(SDValue Op, SelectionDAG &DAG) {
  SDLoc DL(Op);
  SDValue Chain = Op.getOperand(0);
  ISD::CondCode CC = cast<CondCodeSDNode>(Op.getOperand(1))->get();
  SDValue L = Op.getOperand(2), R = Op.getOperand(3), Dest = Op.getOperand(4);
  bool IsInt = L.getValueType() == MVT::i32;

  if (IsInt && ISD::isUnsignedIntSetCC(CC)) {
    IntBuilder B(DAG, DL);
    L = B.fromUnsigned(L);
    R = B.fromUnsigned(R);
  }

  using namespace IC10::CC;
  unsigned Cond;
  bool NoNaN = IsInt || (DAG.isKnownNeverNaN(L) && DAG.isKnownNeverNaN(R));
  switch (CC) {
  case ISD::SETEQ:
  case ISD::SETOEQ:
    Cond = EQ;
    break;
  case ISD::SETNE:
  case ISD::SETUNE:
    Cond = NE;
    break;
  case ISD::SETLT:
  case ISD::SETOLT:
    Cond = LT;
    break;
  case ISD::SETLE:
  case ISD::SETOLE:
    Cond = LE;
    break;
  case ISD::SETGT:
  case ISD::SETOGT:
    Cond = GT;
    break;
  case ISD::SETGE:
  case ISD::SETOGE:
    Cond = GE;
    break;
  // Unsigned for integers, "or unordered" for floats.
  case ISD::SETULT:
    Cond = NoNaN ? LT : NGE;
    break;
  case ISD::SETULE:
    Cond = NoNaN ? LE : NGT;
    break;
  case ISD::SETUGT:
    Cond = NoNaN ? GT : NLE;
    break;
  case ISD::SETUGE:
    Cond = NoNaN ? GE : NLT;
    break;
  case ISD::SETUO:
  case ISD::SETO:
    if (L == R || DAG.isKnownNeverNaN(R)) {
      Cond = CC == ISD::SETUO ? NaN : NotNaN;
      R = L;
      NoNaN = false;
      break;
    }
    [[fallthrough]];
  default:
    // No single branch covers it: test a flag.
    L = DAG.getSetCC(DL, MVT::i32, L, R, CC);
    R = DAG.getConstant(0, DL, MVT::i32);
    Cond = NE;
    NoNaN = true;
    break;
  }
  // The generic codes leave the NaN case to us.
  if (CC >= ISD::SETFALSE2)
    NoNaN = true;
  if (NoNaN)
    Cond |= NoNaNs;
  return DAG.getNode(IC10ISD::BR_CC, DL, MVT::Other, Chain, L, R,
                     DAG.getTargetConstant(Cond, DL, MVT::i32), Dest);
}

//===----------------------------------------------------------------------===//
// Floating point
//===----------------------------------------------------------------------===//

/// Minimum or maximum that prefers a number over a NaN.
static SDValue lowerMinMaxNum(SDValue Op, SelectionDAG &DAG) {
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  SDValue L = Op.getOperand(0), R = Op.getOperand(1);
  bool IsMin =
      Op.getOpcode() == ISD::FMINNUM || Op.getOpcode() == ISD::FMINIMUMNUM;
  // One comparison is enough if only one side can be NaN.
  bool LNever = DAG.isKnownNeverNaN(L), RNever = DAG.isKnownNeverNaN(R);
  bool NoNaNs = FastMinMax || Op->getFlags().hasNoNaNs();
  if (!NoNaNs && LNever != RNever) {
    if (LNever)
      std::swap(L, R);
    return DAG.getSelect(
        DL, VT,
        DAG.getSetCC(DL, MVT::i32, L, R, IsMin ? ISD::SETOLT : ISD::SETOGT), L,
        R);
  }
  // C leaves the sign of a zero open.
  SDNodeFlags Flags = Op->getFlags();
  if (Op.getOpcode() == ISD::FMINNUM || Op.getOpcode() == ISD::FMAXNUM)
    Flags.setNoSignedZeros(true);
  SDValue V =
      DAG.getNode(IsMin ? ISD::FMINIMUM : ISD::FMAXIMUM, DL, VT, L, R, Flags);
  if (NoNaNs)
    return V;
  if (!RNever)
    V = DAG.getSelect(DL, VT, DAG.getSetCC(DL, MVT::i32, R, R, ISD::SETUO), L,
                      V);
  if (!LNever)
    V = DAG.getSelect(DL, VT, DAG.getSetCC(DL, MVT::i32, L, L, ISD::SETUO), R,
                      V);
  return V;
}

static SDValue lowerFP(SDValue Op, SelectionDAG &DAG) {
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  SDValue X = Op.getOperand(0);
  auto Num = [&](double V) { return DAG.getConstantFP(V, DL, VT); };
  auto Un = [&](unsigned Opc, SDValue A) {
    return DAG.getNode(Opc, DL, VT, A);
  };
  auto Bin = [&](unsigned Opc, SDValue A, SDValue B) {
    return DAG.getNode(Opc, DL, VT, A, B);
  };
  auto WithSignOf = [&](SDValue Mag, SDValue Sign) {
    SDValue IsNeg = DAG.getSetCC(DL, MVT::i32, Sign, Num(0), ISD::SETOLT);
    return DAG.getSelect(DL, VT, IsNeg, Un(ISD::FNEG, Mag), Mag);
  };
  auto Wide = [&](SDValue V) {
    return VT == MVT::f64 ? V : DAG.getNode(ISD::FP_EXTEND, DL, MVT::f64, V);
  };

  switch (Op.getOpcode()) {
  case ISD::FREM: {
    // For a non-negative dividend and a positive divisor `mod` is fmod.
    SDValue M = DAG.getNode(IC10ISD::MOD, DL, MVT::f64, Wide(Un(ISD::FABS, X)),
                            Wide(Un(ISD::FABS, Op.getOperand(1))));
    return WithSignOf(DAG.getFPExtendOrRound(M, DL, VT), X);
  }
  case ISD::FCOPYSIGN: {
    SDValue Sign = DAG.getFPExtendOrRound(Op.getOperand(1), DL, VT);
    return WithSignOf(Un(ISD::FABS, X), Sign);
  }
  case ISD::FROUND: {
    // `round` takes ties to even, C wants them away from zero. The addend is
    // the largest number below 0.5, because 0.5 would lift 0.49999999999999994
    // to 1.
    SDValue IsNeg = DAG.getSetCC(DL, MVT::i32, X, Num(0), ISD::SETOLT);
    double Half = std::nextafter(0.5, 0.0);
    SDValue Step = DAG.getSelect(DL, VT, IsNeg, Num(-Half), Num(Half));
    return Un(ISD::FTRUNC, Bin(ISD::FADD, X, Step));
  }
  case ISD::FEXP2:
    return Bin(ISD::FPOW, Num(2), X);
  case ISD::FEXP10:
    return Bin(ISD::FPOW, Num(10), X);
  case ISD::FLOG2:
    return Bin(ISD::FDIV, Un(ISD::FLOG, X), Num(0.69314718055994531));
  case ISD::FLOG10:
    return Bin(ISD::FDIV, Un(ISD::FLOG, X), Num(2.3025850929940457));
  case ISD::FPOWI:
    return Bin(ISD::FPOW, X,
               DAG.getNode(ISD::SINT_TO_FP, DL, VT, Op.getOperand(1)));
  case ISD::FLDEXP:
    return Bin(ISD::FMUL, X,
               Bin(ISD::FPOW, Num(2),
                   DAG.getNode(ISD::SINT_TO_FP, DL, VT, Op.getOperand(1))));
  }
  llvm_unreachable("unexpected floating-point operation");
}

/// The generic expansion uses comparisons for the common classes. For the rest
/// it looks at bits, which the chip cannot do.
SDValue IC10TargetLowering::lowerIsFPClass(SDValue Op,
                                           SelectionDAG &DAG) const {
  SDLoc DL(Op);
  auto Test = FPClassTest(Op.getConstantOperandVal(1));
  auto IsComparison = [](FPClassTest T) {
    switch (unsigned(T & ~fcNan)) {
    case fcNone:
    case fcInf:
    case fcPosInf:
    case fcNegInf:
    case fcZero:
      return (T & fcNan) == fcNone || (T & fcNan) == fcNan;
    case fcSubnormal | fcZero:
      return (T & fcNan) == fcNan;
    case fcNormal:
      return (T & fcNan) == fcNone;
    default:
      return false;
    }
  };
  if (!IsComparison(Test) && !IsComparison(~Test & fcAllFlags)) {
    diagnoseUnsupported(DAG, DL, "unsupported floating-point class test");
    return DAG.getPOISON(Op.getValueType());
  }
  SDNodeFlags Flags = Op->getFlags();
  Flags.setNoFPExcept(true); // There are none.
  return expandIS_FPCLASS(Op.getValueType(), Op.getOperand(0), Test, Flags, DL,
                          DAG);
}

//===----------------------------------------------------------------------===//
// Dispatch
//===----------------------------------------------------------------------===//

SDValue IC10TargetLowering::LowerOperation(SDValue Op,
                                           SelectionDAG &DAG) const {
  SDLoc DL(Op);
  switch (Op.getOpcode()) {
  case ISD::SINT_TO_FP: {
    // From i64: the sum is the only operation that rounds.
    IntBuilder B(DAG, DL);
    auto [Lo, Hi] = DAG.SplitScalar(Op.getOperand(0), DL, MVT::i32, MVT::i32);
    SDValue X = DAG.getNode(ISD::FADD, DL, MVT::f64,
                            B.op(ISD::FMUL, B.fromSigned(Hi), B.num(0x1p32)),
                            B.fromUnsigned(Lo));
    return DAG.getFPExtendOrRound(X, DL, Op.getValueType());
  }
  case ISD::ADD:
  case ISD::SUB:
    return lowerAddSub(Op, DAG);
  case ISD::MUL:
    return lowerMul(Op, DAG);
  case ISD::SDIV:
  case ISD::UDIV:
  case ISD::SREM:
  case ISD::UREM:
    return lowerDivRem(Op, DAG);
  case ISD::SHL:
  case ISD::SRL:
    return lowerShift(Op, DAG);
  case ISD::SIGN_EXTEND_INREG: {
    IntBuilder B(DAG, DL);
    unsigned Bits =
        cast<VTSDNode>(Op.getOperand(1))->getVT().getScalarSizeInBits();
    return B.toInt(B.wrap(B.fromSigned(Op.getOperand(0)), Bits));
  }
  case ISD::UINT_TO_FP: {
    IntBuilder B(DAG, DL);
    SDValue X = Op.getOperand(0);
    if (X.getValueType() == MVT::i64) {
      auto [Lo, Hi] = DAG.SplitScalar(X, DL, MVT::i32, MVT::i32);
      X = DAG.getNode(ISD::FADD, DL, MVT::f64,
                      B.op(ISD::FMUL, B.fromUnsigned(Hi), B.num(0x1p32)),
                      B.fromUnsigned(Lo));
      return DAG.getFPExtendOrRound(X, DL, Op.getValueType());
    }
    X = Op->getFlags().hasNonNeg() ? B.fromSigned(X) : B.fromUnsigned(X);
    return DAG.getFPExtendOrRound(X, DL, Op.getValueType());
  }
  case ISD::FP_TO_UINT: {
    IntBuilder B(DAG, DL);
    SDValue X = DAG.getFPExtendOrRound(Op.getOperand(0), DL, MVT::f64);
    return B.wrapToInt(B.trunc(X));
  }
  case ISD::SETCC:
    return lowerSetCC(Op, DAG);
  case ISD::BR_CC:
    return lowerBrCC(Op, DAG);
  case ISD::GlobalAddress: {
    auto *GA = cast<GlobalAddressSDNode>(Op);
    return DAG.getNode(IC10ISD::WRAPPER, DL, MVT::i32,
                       DAG.getTargetGlobalAddress(GA->getGlobal(), DL, MVT::i32,
                                                  GA->getOffset()));
  }
  case ISD::FMINNUM:
  case ISD::FMAXNUM:
  case ISD::FMINIMUMNUM:
  case ISD::FMAXIMUMNUM:
    return lowerMinMaxNum(Op, DAG);
  case ISD::IS_FPCLASS:
    return lowerIsFPClass(Op, DAG);
  case ISD::BITCAST:
    if (Op.getValueType() == Op.getOperand(0).getValueType())
      return Op.getOperand(0);
    diagnoseUnsupported(
        DAG, DL, "the bits of a floating-point value are not accessible");
    return DAG.getPOISON(Op.getValueType());
  default:
    return lowerFP(Op, DAG);
  }
}

void IC10TargetLowering::ReplaceNodeResults(SDNode *N,
                                            SmallVectorImpl<SDValue> &Results,
                                            SelectionDAG &DAG) const {
  SDLoc DL(N);
  if (N->getOpcode() == ISD::FP_TO_SINT || N->getOpcode() == ISD::FP_TO_UINT) {
    IntBuilder B(DAG, DL);
    SDValue X = B.trunc(DAG.getFPExtendOrRound(N->getOperand(0), DL, MVT::f64));
    SDValue Hi = DAG.getNode(ISD::FFLOOR, DL, MVT::f64,
                             B.op(ISD::FDIV, X, B.num(0x1p32)));
    SDValue Lo = B.op(ISD::FSUB, X, B.op(ISD::FMUL, Hi, B.num(0x1p32)));
    Results.push_back(DAG.getNode(ISD::BUILD_PAIR, DL, MVT::i64,
                                  B.wrapToInt(Lo), B.wrapToInt(Hi)));
    return;
  }
  if (N->getOpcode() != ISD::BITCAST)
    return;
  diagnoseUnsupported(DAG, DL,
                      "the bits of a floating-point value are not accessible");
  Results.push_back(DAG.getPOISON(N->getValueType(0)));
}

//===----------------------------------------------------------------------===//
// Memory loops
//===----------------------------------------------------------------------===//

// Expand MEMCPY and MEMSET:
//
//         end = dst + size
//         if (size == 0) goto done      only if the size is not a constant
//   loop: *dst++ = *src++               or the value
//         if (dst < end) goto loop
//   done:
//
MachineBasicBlock *
IC10TargetLowering::EmitInstrWithCustomInserter(MachineInstr &MI,
                                                MachineBasicBlock *MBB) const {
  bool IsCopy = MI.getOpcode() == IC10::MEMCPY;
  assert((IsCopy || MI.getOpcode() == IC10::MEMSET) && "unexpected pseudo");
  MachineFunction &MF = *MBB->getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  const TargetInstrInfo &TII = *STI.getInstrInfo();
  DebugLoc DL = MI.getDebugLoc();
  auto NewReg = [&] { return MRI.createVirtualRegister(&IC10::GPRRegClass); };

  Register Dst = MI.getOperand(0).getReg();
  MachineOperand Src = MI.getOperand(1), Size = MI.getOperand(2);
  for (MachineOperand *MO : {&Src, &Size})
    if (MO->isReg())
      MO->setIsKill(false);
  MRI.clearKillFlags(Dst);

  MachineFunction::iterator Next = std::next(MBB->getIterator());
  MachineBasicBlock *Loop = MF.CreateMachineBasicBlock(MBB->getBasicBlock());
  MachineBasicBlock *Done = MF.CreateMachineBasicBlock(MBB->getBasicBlock());
  MF.insert(Next, Loop);
  MF.insert(Next, Done);
  Done->splice(Done->begin(), MBB, std::next(MI.getIterator()), MBB->end());
  Done->transferSuccessorsAndUpdatePHIs(MBB);

  Register End = NewReg();
  BuildMI(MBB, DL, TII.get(IC10::ADD), End).addReg(Dst).add(Size);
  if (Size.isReg()) {
    BuildMI(MBB, DL, TII.get(IC10::BCC))
        .add(Size)
        .addImm(0)
        .addImm(IC10::CC::EQ | IC10::CC::NoNaNs)
        .addMBB(Done);
    MBB->addSuccessor(Done);
  }
  MBB->addSuccessor(Loop);

  Register To = NewReg(), ToNext = NewReg();
  BuildMI(Loop, DL, TII.get(TargetOpcode::PHI), To)
      .addReg(Dst)
      .addMBB(MBB)
      .addReg(ToNext)
      .addMBB(Loop);
  MachineOperand Value = Src;
  if (IsCopy) {
    Register From = NewReg(), FromNext = NewReg(), Tmp = NewReg();
    BuildMI(Loop, DL, TII.get(TargetOpcode::PHI), From)
        .addReg(Src.getReg())
        .addMBB(MBB)
        .addReg(FromNext)
        .addMBB(Loop);
    BuildMI(Loop, DL, TII.get(IC10::GET), Tmp).addReg(From).addImm(0);
    BuildMI(Loop, DL, TII.get(IC10::ADD), FromNext).addReg(From).addImm(1);
    Value = MachineOperand::CreateReg(Tmp, /*isDef=*/false);
  }
  BuildMI(Loop, DL, TII.get(IC10::POKE)).addReg(To).addImm(0).add(Value);
  BuildMI(Loop, DL, TII.get(IC10::ADD), ToNext).addReg(To).addImm(1);
  BuildMI(Loop, DL, TII.get(IC10::BCC))
      .addReg(ToNext)
      .addReg(End)
      .addImm(IC10::CC::LT | IC10::CC::NoNaNs)
      .addMBB(Loop);
  Loop->addSuccessor(Loop);
  Loop->addSuccessor(Done);

  MI.eraseFromParent();
  return Done;
}

//===----------------------------------------------------------------------===//
// Calls
//===----------------------------------------------------------------------===//

static constexpr unsigned MaxRegArgs = 8;

SDValue IC10TargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CC, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  MachineFunction &MF = DAG.getMachineFunction();
  bool IsEntry = isIC10EntryFunction(MF.getFunction());
  if (IsEntry && !IsVarArg &&
      all_of(MF.getFunction().args(),
             [](const Argument &A) { return A.use_empty(); })) {
    // Some languages always declare them.
    for (const ISD::InputArg &In : Ins)
      InVals.push_back(DAG.getPOISON(In.VT));
    return Chain;
  }
  if (IsVarArg || Ins.size() > MaxRegArgs || IsEntry) {
    diagnoseUnsupported(
        DAG, DL,
        IsVarArg  ? "variadic functions are not supported"
        : IsEntry ? "the entry function takes no arguments"
                  : "more than 8 argument registers are not supported");
    for (const ISD::InputArg &In : Ins)
      InVals.push_back(DAG.getPOISON(In.VT));
    return Chain;
  }

  SmallVector<CCValAssign, 8> Locs;
  CCState CCInfo(CC, IsVarArg, MF, Locs, *DAG.getContext());
  CCInfo.AnalyzeFormalArguments(Ins, CC_IC10);
  for (const CCValAssign &VA : Locs) {
    Register VReg = MF.addLiveIn(VA.getLocReg(), &IC10::GPRRegClass);
    InVals.push_back(DAG.getCopyFromReg(Chain, DL, VReg, VA.getLocVT()));
  }
  return Chain;
}

SDValue IC10TargetLowering::LowerCall(CallLoweringInfo &CLI,
                                      SmallVectorImpl<SDValue> &InVals) const {
  SelectionDAG &DAG = CLI.DAG;
  const SDLoc &DL = CLI.DL;
  MachineFunction &MF = DAG.getMachineFunction();
  SDValue Chain = CLI.Chain, Callee = CLI.Callee;
  CLI.IsTailCall = false;

  // See IC10FloatBits.cpp.
  if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee)) {
    StringRef Name = G->getGlobal()->getName();
    bool ToLow = Name == IC10ToLowName;
    if (ToLow || Name == IC10FromLowName) {
      InVals.push_back(
          ToLow ? DAG.getNode(IC10ISD::F2I, DL, MVT::i32, CLI.OutVals[0])
                : DAG.getNode(ISD::SINT_TO_FP, DL, MVT::f64, CLI.OutVals[0]));
      return Chain;
    }
  }

  if (CLI.IsVarArg || CLI.Outs.size() > MaxRegArgs) {
    diagnoseUnsupported(
        DAG, DL,
        CLI.IsVarArg ? "variadic calls are not supported"
                     : "more than 8 argument registers are not supported");
    for (const ISD::InputArg &In : CLI.Ins)
      InVals.push_back(DAG.getPOISON(In.VT));
    return Chain;
  }

  SmallVector<CCValAssign, 8> Locs;
  CCState CCInfo(CLI.CallConv, CLI.IsVarArg, MF, Locs, *DAG.getContext());
  CCInfo.AnalyzeCallOperands(CLI.Outs, CC_IC10);

  // Pass by-value aggregates as the address of a copy.
  SmallVector<SDValue, 8> Args(CLI.OutVals.begin(), CLI.OutVals.end());
  for (auto [Out, Arg] : zip_equal(CLI.Outs, Args)) {
    if (!Out.Flags.isByVal())
      continue;
    unsigned Size = Out.Flags.getByValSize();
    Align Alignment = Out.Flags.getNonZeroByValAlign();
    int FI = MF.getFrameInfo().CreateStackObject(Size, Alignment, false);
    SDValue Copy = DAG.getFrameIndex(FI, MVT::i32);
    Chain = DAG.getMemcpy(Chain, DL, Copy, Arg,
                          DAG.getConstant(Size, DL, MVT::i32), Alignment,
                          Alignment, /*isVol=*/false, /*AlwaysInline=*/true,
                          /*CI=*/nullptr, std::nullopt, MachinePointerInfo(),
                          MachinePointerInfo());
    Arg = Copy;
  }

  Chain = DAG.getCALLSEQ_START(Chain, 0, 0, DL);
  SDValue Glue;
  SmallVector<SDValue, 12> Ops(2);
  for (auto [VA, Arg] : zip_equal(Locs, Args)) {
    Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(), Arg, Glue);
    Glue = Chain.getValue(1);
    Ops.push_back(DAG.getRegister(VA.getLocReg(), VA.getLocVT()));
  }

  if (auto *G = dyn_cast<GlobalAddressSDNode>(Callee))
    Callee = DAG.getTargetGlobalAddress(G->getGlobal(), DL, MVT::i32);
  else if (auto *E = dyn_cast<ExternalSymbolSDNode>(Callee))
    Callee = DAG.getTargetExternalSymbol(E->getSymbol(), MVT::i32);

  Ops[0] = Chain;
  Ops[1] = Callee;
  Ops.insert(Ops.begin() + 2,
             DAG.getRegisterMask(STI.getRegisterInfo()->getCallPreservedMask(
                 MF, CLI.CallConv)));
  if (Glue)
    Ops.push_back(Glue);
  Chain =
      DAG.getNode(IC10ISD::CALL, DL, DAG.getVTList(MVT::Other, MVT::Glue), Ops);
  Chain = DAG.getCALLSEQ_END(Chain, 0, 0, Chain.getValue(1), DL);
  Glue = Chain.getValue(1);

  SmallVector<CCValAssign, 8> RetLocs;
  CCState RetInfo(CLI.CallConv, CLI.IsVarArg, MF, RetLocs, *DAG.getContext());
  RetInfo.AnalyzeCallResult(CLI.Ins, RetCC_IC10);
  for (const CCValAssign &VA : RetLocs) {
    SDValue V =
        DAG.getCopyFromReg(Chain, DL, VA.getLocReg(), VA.getLocVT(), Glue);
    Chain = V.getValue(1);
    Glue = V.getValue(2);
    InVals.push_back(V);
  }
  return Chain;
}

bool IC10TargetLowering::CanLowerReturn(
    CallingConv::ID CC, MachineFunction &MF, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs, LLVMContext &Context,
    const Type *RetTy) const {
  SmallVector<CCValAssign, 8> Locs;
  CCState CCInfo(CC, IsVarArg, MF, Locs, Context);
  return CCInfo.CheckReturn(Outs, RetCC_IC10);
}

SDValue
IC10TargetLowering::LowerReturn(SDValue Chain, CallingConv::ID CC,
                                bool IsVarArg,
                                const SmallVectorImpl<ISD::OutputArg> &Outs,
                                const SmallVectorImpl<SDValue> &OutVals,
                                const SDLoc &DL, SelectionDAG &DAG) const {
  MachineFunction &MF = DAG.getMachineFunction();
  // Nobody reads the exit code.
  if (isIC10EntryFunction(MF.getFunction()))
    return DAG.getNode(IC10ISD::RET, DL, MVT::Other, Chain);

  SmallVector<CCValAssign, 8> Locs;
  CCState CCInfo(CC, IsVarArg, MF, Locs, *DAG.getContext());
  CCInfo.AnalyzeReturn(Outs, RetCC_IC10);

  SDValue Glue;
  SmallVector<SDValue, 10> Ops(1);
  for (auto [VA, Val] : zip_equal(Locs, OutVals)) {
    Chain = DAG.getCopyToReg(Chain, DL, VA.getLocReg(), Val, Glue);
    Glue = Chain.getValue(1);
    Ops.push_back(DAG.getRegister(VA.getLocReg(), VA.getLocVT()));
  }
  Ops[0] = Chain;
  if (Glue)
    Ops.push_back(Glue);
  return DAG.getNode(IC10ISD::RET, DL, MVT::Other, Ops);
}

//===----------------------------------------------------------------------===//
// Inline assembly
//===----------------------------------------------------------------------===//

// "r" is a register. "F" is any numeric constant, so "rF" matches everything
// that the chip accepts as a value.
TargetLowering::ConstraintType
IC10TargetLowering::getConstraintType(StringRef Constraint) const {
  if (Constraint == "r")
    return C_RegisterClass;
  if (Constraint == "F")
    return C_Other;
  return TargetLowering::getConstraintType(Constraint);
}

std::pair<unsigned, const TargetRegisterClass *>
IC10TargetLowering::getRegForInlineAsmConstraint(const TargetRegisterInfo *TRI,
                                                 StringRef Constraint,
                                                 MVT VT) const {
  if (Constraint == "r")
    return {0U, &IC10::GPRRegClass};
  return TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
}

void IC10TargetLowering::LowerAsmOperandForConstraint(SDValue Op,
                                                      StringRef Constraint,
                                                      std::vector<SDValue> &Ops,
                                                      SelectionDAG &DAG) const {
  if (Constraint != "F")
    return TargetLowering::LowerAsmOperandForConstraint(Op, Constraint, Ops,
                                                        DAG);
  SDLoc DL(Op);
  if (auto *C = dyn_cast<ConstantFPSDNode>(Op)) {
    if (!C->isNaN())
      Ops.push_back(
          DAG.getTargetConstantFP(C->getValueAPF(), DL, Op.getValueType()));
  } else if (auto *C = dyn_cast<ConstantSDNode>(Op)) {
    Ops.push_back(DAG.getSignedTargetConstant(C->getSExtValue(), DL, MVT::i32));
  }
}
