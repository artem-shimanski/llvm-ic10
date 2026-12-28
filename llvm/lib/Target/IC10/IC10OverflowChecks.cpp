//===-- IC10OverflowChecks.cpp - Arithmetic that traps -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A double holds any sum and, close enough, any product of 32-bit integers, so
// overflow is a comparison with the limits. The generic expansion works on
// halves of the numbers instead and takes up to 40 lines.
//
// Programs with such checks are also full of blocks that only trap. This pass
// leaves one of them.
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/Pass.h"

using namespace llvm;

#define DEBUG_TYPE "ic10-overflow-checks"

namespace {
class IC10OverflowChecks : public FunctionPass {
public:
  static char ID;
  IC10OverflowChecks() : FunctionPass(ID) {}

  StringRef getPassName() const override { return "IC10 Overflow Checks"; }
  bool runOnFunction(Function &F) override;
};
} // namespace

char IC10OverflowChecks::ID = 0;

INITIALIZE_PASS(IC10OverflowChecks, DEBUG_TYPE, "IC10 Overflow Checks", false,
                false)

FunctionPass *llvm::createIC10OverflowChecksPass() {
  return new IC10OverflowChecks();
}

static bool isTrapBlock(const BasicBlock *BB) {
  auto *Trap = dyn_cast<IntrinsicInst>(&BB->front());
  return Trap && Trap->getIntrinsicID() == Intrinsic::trap &&
         isa_and_nonnull<UnreachableInst>(Trap->getNextNode());
}

/// Whether the program stops when Overflow is true.
static bool leadsToTrap(const Value *Overflow) {
  return all_of(Overflow->users(), [&](const User *U) {
    auto *Br = dyn_cast<CondBrInst>(U);
    return Br && isTrapBlock(Br->getSuccessor(0));
  });
}

static Value *createCheck(WithOverflowInst *Op, IRBuilder<> &B) {
  Value *L = Op->getLHS(), *R = Op->getRHS();
  Instruction::BinaryOps Opcode = Op->getBinaryOp();
  bool IsAdd = Opcode == Instruction::Add, IsMul = Opcode == Instruction::Mul;
  if (auto *C = dyn_cast<ConstantInt>(R); C && Op->isSigned() && !IsMul) {
    // One comparison tells whether L is too close to a limit.
    int64_t Step = IsAdd ? C->getSExtValue() : -C->getSExtValue();
    if (Step > 0)
      return B.CreateICmpSGT(L, B.getInt32(uint32_t(INT32_MAX - Step)));
    if (Step > INT32_MIN)
      return B.CreateICmpSLT(L, B.getInt32(uint32_t(INT32_MIN - Step)));
  }
  Type *DoubleTy = B.getDoubleTy();
  auto Convert = [&](Value *V) {
    return Op->isSigned() ? B.CreateSIToFP(V, DoubleTy)
                          : B.CreateUIToFP(V, DoubleTy);
  };
  Value *X = Convert(L), *Y = Convert(R);
  X = IsAdd   ? B.CreateFAdd(X, Y)
      : IsMul ? B.CreateFMul(X, Y)
              : B.CreateFSub(X, Y);
  auto Num = [&](double V) { return ConstantFP::get(DoubleTy, V); };
  if (!Op->isSigned())
    return IsAdd || IsMul ? B.CreateFCmpOGE(X, Num(0x1p32))
                          : B.CreateFCmpOLT(X, Num(0));
  // The limits are -2^31 and 2^31 - 1, which is symmetric around -0.5.
  Value *Distance =
      B.CreateUnaryIntrinsic(Intrinsic::fabs, B.CreateFAdd(X, Num(0.5)));
  return B.CreateFCmpOGT(Distance, Num(2147483647.5));
}

static void replaceCheck(WithOverflowInst *Op) {
  IRBuilder<> B(Op);
  SmallVector<ExtractValueInst *, 4> Results, Overflows;
  for (User *U : Op->users()) {
    auto *Extract = dyn_cast<ExtractValueInst>(U);
    if (!Extract)
      return;
    (Extract->getIndices()[0] ? Overflows : Results).push_back(Extract);
  }
  // Without a use after an overflow the result needs no wrap.
  bool IsSafe =
      Op->isSigned() && !Overflows.empty() && all_of(Overflows, leadsToTrap);
  if (!Results.empty()) {
    Value *Result =
        B.CreateBinOp(Op->getBinaryOp(), Op->getLHS(), Op->getRHS());
    if (auto *I = dyn_cast<BinaryOperator>(Result); I && IsSafe)
      I->setHasNoSignedWrap(true);
    for (ExtractValueInst *Extract : Results) {
      Extract->replaceAllUsesWith(Result);
      Extract->eraseFromParent();
    }
  }
  if (!Overflows.empty()) {
    Value *Check = createCheck(Op, B);
    for (ExtractValueInst *Extract : Overflows) {
      Extract->replaceAllUsesWith(Check);
      Extract->eraseFromParent();
    }
  }
  Op->eraseFromParent();
}

bool IC10OverflowChecks::runOnFunction(Function &F) {
  SmallVector<WithOverflowInst *, 8> Checks;
  for (Instruction &I : instructions(F))
    if (auto *Op = dyn_cast<WithOverflowInst>(&I);
        Op && Op->getLHS()->getType()->isIntegerTy(32))
      Checks.push_back(Op);
  for (WithOverflowInst *Op : Checks)
    replaceCheck(Op);

  BasicBlock *Trap = nullptr;
  bool Merged = false;
  for (BasicBlock &BB : make_early_inc_range(F)) {
    if (&BB == &F.getEntryBlock() || !isTrapBlock(&BB))
      continue;
    if (!Trap) {
      Trap = &BB;
      continue;
    }
    BB.replaceAllUsesWith(Trap);
    BB.eraseFromParent();
    Merged = true;
  }
  return !Checks.empty() || Merged;
}
