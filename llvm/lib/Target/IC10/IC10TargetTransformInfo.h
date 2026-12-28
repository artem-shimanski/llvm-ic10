//===-- IC10TargetTransformInfo.h - IC10 cost model -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_IC10_IC10TARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_IC10_IC10TARGETTRANSFORMINFO_H

#include "IC10TargetMachine.h"
#include "llvm/CodeGen/BasicTTIImpl.h"

namespace llvm {

/// A program has 128 lines and runs 128 lines per tick, so nothing that trades
/// size for speed pays off.
class IC10TTIImpl final : public BasicTTIImplBase<IC10TTIImpl> {
  using BaseT = BasicTTIImplBase<IC10TTIImpl>;
  using TTI = TargetTransformInfo;
  friend BaseT;

  const IC10Subtarget *ST;
  const IC10TargetLowering *TLI;

  const IC10Subtarget *getST() const { return ST; }
  const IC10TargetLowering *getTLI() const { return TLI; }

public:
  IC10TTIImpl(const IC10TargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()), ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()) {}

  // A table costs a line per element to initialise.
  bool shouldBuildLookupTables() const override { return false; }

  unsigned getNumberOfRegisters(unsigned ClassID) const override {
    return ClassID == 1 ? 0 : 16; // Class 1 holds vectors.
  }

  void getUnrollingPreferences(Loop *L, ScalarEvolution &SE,
                               TTI::UnrollingPreferences &UP,
                               OptimizationRemarkEmitter *ORE) const override {
    UP.Threshold = UP.OptSizeThreshold = 0;
    UP.PartialThreshold = UP.PartialOptSizeThreshold = 0;
    UP.Partial = UP.Runtime = UP.UpperBound = false;
  }

  // Numbers are free operands: keep them at their uses.
  InstructionCost getIntImmCost(const APInt &Imm, Type *Ty,
                                TTI::TargetCostKind CostKind) const override {
    return TTI::TCC_Free;
  }
  InstructionCost
  getIntImmCostInst(unsigned Opc, unsigned Idx, const APInt &Imm, Type *Ty,
                    TTI::TargetCostKind CostKind,
                    Instruction *Inst = nullptr) const override {
    return TTI::TCC_Free;
  }
  InstructionCost
  getIntImmCostIntrin(Intrinsic::ID IID, unsigned Idx, const APInt &Imm,
                      Type *Ty, TTI::TargetCostKind CostKind) const override {
    return TTI::TCC_Free;
  }
};
} // namespace llvm

#endif
