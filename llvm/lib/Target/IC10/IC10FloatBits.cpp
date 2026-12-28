//===-- IC10FloatBits.cpp - Doubles that travel as integers -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The chip cannot see the bits of a double. Some frontends still move doubles
// around as i64 or as two i32: the payload of a Swift enum has one type for all
// cases, and so has the one of `Double?`.
//
// To make that work, the i32 with the lower half stands for the whole double:
// it is the register with the double itself. The upper half is 0 and nobody
// looks at it. Memory agrees with that, because a double and its lower half
// both live in the first cell.
//
// The pass runs on modules of such frontends, before the optimizer gets to
// fold anything. It
//   - replaces bitcasts by calls that only the instruction selection knows,
//   - finds constants that are bits of a double. The frontend has folded these
//     bitcasts already, so this is a guess: see isUpperHalf.
// It runs a second time after the optimizer, for bitcasts that come from memory
// that is written with one type and read with the other.
//
// Bitcasts in code that computes with the bits stay. Those that the optimizer
// does not turn into something else are reported as errors later.
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "IC10IRPasses.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PatternMatch.h"
#include <cmath>

using namespace llvm;
using namespace llvm::PatternMatch;

#define DEBUG_TYPE "ic10-float-bits"

namespace {
class BitsHider {
  Module &M;
  Type *DoubleTy, *IntTy, *LongTy;
  Function *ToLow = nullptr, *FromLow = nullptr;

public:
  explicit BitsHider(Module &M)
      : M(M), DoubleTy(Type::getDoubleTy(M.getContext())),
        IntTy(Type::getInt32Ty(M.getContext())),
        LongTy(Type::getInt64Ty(M.getContext())) {}

  /// Returns whether a double is made from bits somewhere.
  bool hideCasts();
  void hideConstants();

private:
  Function *declare(StringRef Name, Type *To, Type *From);
  void declareCalls();
  Value *createLow(double V, IRBuilder<> &B);
  void hideOperands(Instruction &I);
  Value *hideAggregate(Constant *C, Instruction *Before);
  void hideInitializer(GlobalVariable &GV, IRBuilder<> &B);
};
} // namespace

//===----------------------------------------------------------------------===//
// Bitcasts
//===----------------------------------------------------------------------===//

/// Whether I only moves an i64 operand, whole or in halves.
static bool isMove(const Instruction *I) {
  if (I->getOpcode() == Instruction::LShr)
    return match(I->getOperand(1), m_SpecificInt(32));
  return isa<PHINode, SelectInst, FreezeInst, TruncInst, StoreInst, ReturnInst,
             InsertValueInst>(I) ||
         (isa<CallBase>(I) && !isa<IntrinsicInst>(I));
}

/// Whether V is an i64 that is only passed on, or put together from halves.
static bool isMoved(const Value *V, unsigned Depth = 0) {
  Value *L, *R;
  if (Depth < 6 && match(V, m_Or(m_Value(L), m_Value(R))))
    return isMoved(L, Depth + 1) && isMoved(R, Depth + 1);
  if (Depth < 6 && (match(V, m_And(m_Value(L), m_SpecificInt(0xffffffff))) ||
                    match(V, m_And(m_Value(L), m_SpecificInt(~0xffffffffull)))))
    return isMoved(L, Depth + 1);
  return match(V, m_ZExt(m_Value())) ||
         match(V, m_Shl(m_Value(), m_SpecificInt(32))) ||
         isa<PHINode, SelectInst, FreezeInst, LoadInst, ExtractValueInst,
             Argument, Constant>(V) ||
         (isa<CallBase>(V) && !isa<IntrinsicInst>(V));
}

Function *BitsHider::declare(StringRef Name, Type *To, Type *From) {
  auto *F = cast<Function>(M.getOrInsertFunction(Name, To, From).getCallee());
  F->setDoesNotAccessMemory();
  F->setDoesNotThrow();
  F->setSpeculatable();
  F->addFnAttr(Attribute::WillReturn);
  F->addFnAttr(Attribute::NoCallback);
  return F;
}

void BitsHider::declareCalls() {
  ToLow = declare(IC10ToLowName, IntTy, DoubleTy);
  FromLow = declare(IC10FromLowName, DoubleTy, IntTy);
}

bool BitsHider::hideCasts() {
  SmallVector<BitCastInst *, 16> Casts;
  bool HasFromBits = false;
  for (Function &F : M)
    for (Instruction &I : instructions(F)) {
      auto *Cast = dyn_cast<BitCastInst>(&I);
      if (!Cast)
        continue;
      if (Cast->getSrcTy() == LongTy && Cast->getDestTy() == DoubleTy) {
        if (!isMoved(Cast->getOperand(0)))
          continue;
        HasFromBits = true;
        Casts.push_back(Cast);
      } else if (Cast->getSrcTy() == DoubleTy && Cast->getDestTy() == LongTy) {
        if (all_of(Cast->users(),
                   [](User *U) { return isMove(cast<Instruction>(U)); }))
          Casts.push_back(Cast);
      }
    }
  if (Casts.empty())
    return false;
  declareCalls();
  for (BitCastInst *Cast : Casts) {
    IRBuilder<> B(Cast);
    Value *X = Cast->getOperand(0);
    Value *New = Cast->getDestTy() == DoubleTy
                     ? B.CreateCall(FromLow, B.CreateTrunc(X, IntTy))
                     : B.CreateZExt(B.CreateCall(ToLow, X), LongTy);
    Cast->replaceAllUsesWith(New);
    Cast->eraseFromParent();
  }
  return HasFromBits;
}

//===----------------------------------------------------------------------===//
// Constants
//===----------------------------------------------------------------------===//

/// Whether C looks like the upper half of a double: one between 2^-200 and
/// 2^200 or an infinity. As integers these are above 860 million or below
/// -1.2 billion, except for the negative infinity.
static bool isUpperHalf(const Value *V) {
  auto *C = dyn_cast<ConstantInt>(V);
  if (!C || !C->getType()->isIntegerTy(32))
    return false;
  uint32_t Bits = C->getZExtValue();
  int Exponent = int(Bits >> 20 & 0x7ff) - 1023;
  return std::abs(Exponent) <= 200 || (Bits & 0x7fffffff) == 0x7ff00000;
}

/// The same for all of the bits.
static bool isDoubleBits(const Value *V) {
  auto *C = dyn_cast<ConstantInt>(V);
  return C && C->getType()->isIntegerTy(64) &&
         isUpperHalf(ConstantInt::get(C->getContext(),
                                      C->getValue().extractBits(32, 32)));
}

static bool isLowerHalf(const Value *V) {
  return (isa<ConstantInt>(V) || isa<UndefValue>(V)) &&
         V->getType()->isIntegerTy(32);
}

static double joinHalves(const Value *Low, const Value *High) {
  uint64_t Bits = cast<ConstantInt>(High)->getZExtValue() << 32;
  if (auto *C = dyn_cast<ConstantInt>(Low))
    Bits |= C->getZExtValue();
  return bit_cast<double>(Bits);
}

/// The i32 that stands for V.
Value *BitsHider::createLow(double V, IRBuilder<> &B) {
  if (V == std::trunc(V) && std::abs(V) < 0x1p31 && !std::signbit(V))
    return B.getInt32(uint32_t(V));
  return B.CreateCall(ToLow, ConstantFP::get(DoubleTy, V));
}

/// Parts of an initializer with their offsets.
static void
collectCells(Constant *C, uint64_t Offset, const DataLayout &DL,
             SmallVectorImpl<std::pair<uint64_t, Constant *>> &Out) {
  if (isa<ConstantInt>(C)) {
    Out.push_back({Offset, C});
  } else if (isa<ConstantStruct>(C)) {
    const StructLayout *SL = DL.getStructLayout(cast<StructType>(C->getType()));
    for (unsigned I = 0; I != C->getNumOperands(); ++I)
      collectCells(C->getAggregateElement(I), Offset + SL->getElementOffset(I),
                   DL, Out);
  } else if (isa<ConstantArray, ConstantDataArray>(C)) {
    auto *Ty = cast<ArrayType>(C->getType());
    uint64_t Stride = DL.getTypeAllocSize(Ty->getElementType());
    for (unsigned I = 0; I != Ty->getNumElements(); ++I)
      collectCells(C->getAggregateElement(I), Offset + I * Stride, DL, Out);
  }
}

/// Variables get their doubles when the program starts.
void BitsHider::hideInitializer(GlobalVariable &GV, IRBuilder<> &B) {
  if (!GV.hasInitializer())
    return;
  const DataLayout &DL = M.getDataLayout();
  SmallVector<std::pair<uint64_t, Constant *>, 8> Cells;
  collectCells(GV.getInitializer(), 0, DL, Cells);
  auto Put = [&](uint64_t Offset, Value *V) {
    B.CreateStore(V, B.CreateConstGEP1_32(B.getInt8Ty(), &GV, Offset));
    GV.setConstant(false);
  };
  for (unsigned I = 0; I != Cells.size(); ++I) {
    auto [Offset, C] = Cells[I];
    if (isDoubleBits(C)) {
      double V = cast<ConstantInt>(C)->getValue().bitsToDouble();
      Put(Offset, B.CreateZExt(createLow(V, B), LongTy));
    } else if (I && isUpperHalf(C) && isLowerHalf(Cells[I - 1].second) &&
               Cells[I - 1].first + 4 == Offset) {
      Put(Offset - 4, createLow(joinHalves(Cells[I - 1].second, C), B));
      Put(Offset, B.getInt32(0));
    }
  }
}

/// Rebuilds a constant structure that has a double in it.
Value *BitsHider::hideAggregate(Constant *C, Instruction *Before) {
  IRBuilder<> B(Before);
  Value *New = C;
  for (unsigned I = 0; I != C->getNumOperands(); ++I) {
    Constant *Part = C->getAggregateElement(I);
    if (isDoubleBits(Part)) {
      double V = cast<ConstantInt>(Part)->getValue().bitsToDouble();
      New = B.CreateInsertValue(New, B.CreateZExt(createLow(V, B), LongTy), I);
    } else if (I && isUpperHalf(Part) &&
               isLowerHalf(C->getAggregateElement(I - 1))) {
      double V = joinHalves(C->getAggregateElement(I - 1), Part);
      New = B.CreateInsertValue(New, createLow(V, B), I - 1);
      New = B.CreateInsertValue(New, B.getInt32(0), I);
    }
  }
  return New;
}

/// The operand with the lower half if High has the upper one.
static Use *findLowerHalf(Use &High) {
  auto *I = cast<Instruction>(High.getUser());
  Use *Low = nullptr;
  if (auto *Phi = dyn_cast<PHINode>(I)) {
    auto *Prev = dyn_cast_or_null<PHINode>(I->getPrevNode());
    int Index =
        Prev ? Prev->getBasicBlockIndex(Phi->getIncomingBlock(High)) : -1;
    if (Index >= 0)
      Low = &Prev->getOperandUse(Index);
  } else if (auto *Call = dyn_cast<CallBase>(I)) {
    if (Call->isArgOperand(&High) && High.getOperandNo() > 0)
      Low = &Call->getOperandUse(High.getOperandNo() - 1);
  } else if (auto *Insert = dyn_cast<InsertValueInst>(I)) {
    auto *Prev = dyn_cast<InsertValueInst>(Insert->getAggregateOperand());
    if (Prev && Prev->getNumIndices() == Insert->getNumIndices() &&
        Prev->getIndices().drop_back() == Insert->getIndices().drop_back() &&
        Prev->getIndices().back() + 1 == Insert->getIndices().back())
      Low =
          &Prev->getOperandUse(InsertValueInst::getInsertedValueOperandIndex());
  } else if (auto *Store = dyn_cast<StoreInst>(I)) {
    const DataLayout &DL = I->getDataLayout();
    auto Locate = [&](StoreInst *S) {
      APInt Offset(32, 0);
      Value *Base = S->getPointerOperand()->stripAndAccumulateConstantOffsets(
          DL, Offset, true);
      return std::pair(Base, Offset.getSExtValue());
    };
    auto [Base, Offset] = Locate(Store);
    for (Instruction *P = I->getPrevNode(); P && !Low; P = P->getPrevNode())
      if (auto *Prev = dyn_cast<StoreInst>(P);
          Prev && Locate(Prev) == std::pair(Base, Offset - 4))
        Low = &Prev->getOperandUse(0);
  }
  return Low && isLowerHalf(Low->get()) ? Low : nullptr;
}

void BitsHider::hideOperands(Instruction &I) {
  for (Use &U : I.operands()) {
    auto *C = dyn_cast<Constant>(U);
    if (!C)
      continue;
    Instruction *Before = &I;
    if (auto *Phi = dyn_cast<PHINode>(&I))
      Before = Phi->getIncomingBlock(U)->getTerminator();
    if (isa<ConstantStruct>(C)) {
      U.set(hideAggregate(C, Before));
    } else if (isDoubleBits(C)) {
      IRBuilder<> B(Before);
      double V = cast<ConstantInt>(C)->getValue().bitsToDouble();
      U.set(B.CreateZExt(createLow(V, B), LongTy));
    } else if (isUpperHalf(C)) {
      Use *Low = findLowerHalf(U);
      if (!Low)
        continue;
      if (!isa<PHINode>(I))
        Before = cast<Instruction>(Low->getUser());
      IRBuilder<> B(Before);
      Low->set(createLow(joinHalves(Low->get(), C), B));
      U.set(B.getInt32(0));
    }
  }
}

void BitsHider::hideConstants() {
  for (Function &F : M)
    for (Instruction &I : make_early_inc_range(instructions(F)))
      if (isMove(&I))
        hideOperands(I);

  Function *Main = M.getFunction("main");
  if (!Main || Main->isDeclaration())
    return;
  IRBuilder<> B(&*Main->getEntryBlock().getFirstInsertionPt());
  for (GlobalVariable &GV : M.globals())
    hideInitializer(GV, B);
}

PreservedAnalyses IC10FloatBitsPass::run(Module &M, ModuleAnalysisManager &) {
  if (!M.getModuleFlag(IC10AdoptedFlag))
    return PreservedAnalyses::all();
  BitsHider Hider(M);
  // Without a bitcast from bits, the constants are integers.
  if (Hider.hideCasts() && BeforeOptimizer)
    Hider.hideConstants();
  return PreservedAnalyses::none();
}
