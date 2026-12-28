//===-- IC10WidenBooleans.cpp - Truth values in registers -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// An i1 that lives across blocks gets a register whose upper bits are unknown,
// so every use has to mask it. This pass keeps such values as an i32 that is 0
// or 1 and says so with `trunc nuw`, which IC10TargetLowering turns into
// AssertZext.
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Pass.h"

using namespace llvm;

#define DEBUG_TYPE "ic10-widen-booleans"

namespace {
class IC10WidenBooleans : public FunctionPass {
public:
  static char ID;
  IC10WidenBooleans() : FunctionPass(ID) {}

  StringRef getPassName() const override { return "IC10 Widen Booleans"; }
  bool runOnFunction(Function &F) override;
};
} // namespace

char IC10WidenBooleans::ID = 0;

INITIALIZE_PASS(IC10WidenBooleans, DEBUG_TYPE, "IC10 Widen Booleans", false,
                false)

FunctionPass *llvm::createIC10WidenBooleansPass() {
  return new IC10WidenBooleans();
}

bool IC10WidenBooleans::runOnFunction(Function &F) {
  SmallVector<PHINode *, 8> Phis;
  for (BasicBlock &BB : F)
    for (PHINode &Phi : BB.phis())
      if (Phi.getType()->isIntegerTy(1))
        Phis.push_back(&Phi);

  for (PHINode *Phi : Phis) {
    BasicBlock *BB = Phi->getParent();
    IRBuilder<> B(Phi);
    PHINode *Wide = B.CreatePHI(B.getInt32Ty(), Phi->getNumIncomingValues());
    B.SetInsertPoint(BB->getFirstInsertionPt());
    Value *Narrow = B.CreateTrunc(Wide, B.getInt1Ty(), "", /*IsNUW=*/true);
    // A block can come in more than once and then needs the same value.
    SmallDenseMap<BasicBlock *, Value *, 4> Extended;
    for (auto [Value, From] : zip(Phi->incoming_values(), Phi->blocks())) {
      auto &Ext = Extended[From];
      if (!Ext) {
        B.SetInsertPoint(From->getTerminator());
        Ext = B.CreateZExt(Value, B.getInt32Ty());
      }
      Wide->addIncoming(Ext, From);
    }
    Phi->replaceAllUsesWith(Narrow);
    Phi->eraseFromParent();
  }
  return !Phis.empty();
}
