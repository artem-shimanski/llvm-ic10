//===-- IC10MCTargetDesc.h - IC10 MC descriptions -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_IC10_MCTARGETDESC_IC10MCTARGETDESC_H
#define LLVM_LIB_TARGET_IC10_MCTARGETDESC_IC10MCTARGETDESC_H

#include "llvm/MC/MCInstrDesc.h"
#include "llvm/Support/ErrorHandling.h"

namespace llvm {
namespace IC10 {

enum OperandType : unsigned {
  /// A register or a numeric constant.
  OPERAND_VALUE = MCOI::OPERAND_FIRST_TARGET,
};

/// Branch conditions. The chip has no "not less than" and the like. They exist
/// here because a < b and a >= b are both false for NaN, so inverting an
/// ordered comparison gives a condition that takes two lines to print.
namespace CC {
enum CondCode : unsigned {
  EQ,
  NE,
  LT,
  GE,
  LE,
  GT,
  NLT,
  NGE,
  NLE,
  NGT,
  NaN,
  NotNaN,
  /// Something is on a port, or nothing. The first operand is the port: a
  /// register, a number, or -1 for the housing. The second one is unused.
  Connected,
  NotConnected
};
/// Set when neither operand can be NaN, which makes GE the inverse of LT.
constexpr unsigned NoNaNs = 16;

inline unsigned getOpposite(unsigned Code) {
  if (Code & NoNaNs)
    return Code ^ 1;
  switch (Code) {
  case EQ:
    return NE;
  case NE:
    return EQ;
  case LT:
  case GE:
  case LE:
  case GT:
    return Code + (NLT - LT);
  case NLT:
  case NGE:
  case NLE:
  case NGT:
    return Code - (NLT - LT);
  case NaN:
    return NotNaN;
  case NotNaN:
    return NaN;
  case Connected:
    return NotConnected;
  case NotConnected:
    return Connected;
  }
  llvm_unreachable("invalid IC10 condition code");
}

/// True if the chip cannot test the condition with one branch.
inline bool needsTwoLines(unsigned Code) {
  Code &= ~NoNaNs;
  return (Code >= NLT && Code <= NGT) || Code == NotNaN;
}
} // namespace CC
} // namespace IC10
} // namespace llvm

#define GET_REGINFO_ENUM
#include "IC10GenRegisterInfo.inc"

#define GET_INSTRINFO_ENUM
#include "IC10GenInstrInfo.inc"

#define GET_SUBTARGETINFO_ENUM
#include "IC10GenSubtargetInfo.inc"

#endif
