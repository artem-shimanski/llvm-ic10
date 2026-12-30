//===-- IC10IRPasses.h - IR passes for the optimizer -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_IC10_IC10IRPASSES_H
#define LLVM_LIB_TARGET_IC10_IC10IRPASSES_H

#include "llvm/IR/DataLayout.h"
#include "llvm/IR/PassManager.h"

namespace llvm {

/// Adapts a module made for another target, describes the device functions to
/// the optimizer and makes everything but `main` internal.
class IC10PreparePass : public RequiredPassInfoMixin<IC10PreparePass> {
  DataLayout Layout;

public:
  explicit IC10PreparePass(DataLayout Layout) : Layout(std::move(Layout)) {}
  PreservedAnalyses run(Module &M, ModuleAnalysisManager &AM);
};

/// Replaces the functions that publish values for other chips and read them by
/// accesses to single cells: see IC10Links.cpp.
void expandIC10Links(Module &M);
/// Reports variables that chips of one project would share in the simulator but
/// not in the game. Does nothing without -mllvm -ic10-project.
void checkIC10SharedVariables(Module &M);

/// Reports a program that needs the heap once, not for every instruction of the
/// allocator.
class IC10CheckHeapPass : public RequiredPassInfoMixin<IC10CheckHeapPass> {
public:
  PreservedAnalyses run(Module &M, ModuleAnalysisManager &AM);
};

/// Set on modules that were made for another target.
constexpr const char *IC10AdoptedFlag = "ic10.adopted";

/// Lets doubles travel as integers in such modules: see IC10FloatBits.cpp.
class IC10FloatBitsPass : public RequiredPassInfoMixin<IC10FloatBitsPass> {
  bool BeforeOptimizer;

public:
  explicit IC10FloatBitsPass(bool BeforeOptimizer)
      : BeforeOptimizer(BeforeOptimizer) {}
  PreservedAnalyses run(Module &M, ModuleAnalysisManager &AM);
};
} // namespace llvm

#endif
