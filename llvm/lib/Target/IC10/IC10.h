//===-- IC10.h - IC10 code generator interface -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_IC10_IC10_H
#define LLVM_LIB_TARGET_IC10_IC10_H

#include "MCTargetDesc/IC10MCTargetDesc.h"

namespace llvm {
class Function;
class FunctionPass;
class IC10TargetMachine;
class Module;
class ModulePass;
class PassRegistry;

/// Number of stack cells on the chip, and so the size of the address space.
constexpr unsigned IC10StackCells = 512;
/// First address handed out. Address 0 stays unused so that no object compares
/// equal to a null pointer.
constexpr unsigned IC10FirstCell = 1;
/// Module flag: how many cells from there on the values take that the program
/// publishes for other chips. See IC10Links.cpp.
constexpr const char *IC10PublishedFlag = "ic10.published";
/// The first cell for the data of the program itself.
unsigned getIC10FirstFreeCell(const Module &M);
/// Resolved by the asm printer to the first cell after all static data.
constexpr const char *IC10StackStartSymbol = "__ic10_stack_start";

/// Functions of IC10FloatBits.cpp: a double as an i32 in the same register, and
/// back. The instruction selection removes them.
constexpr const char *IC10ToLowName = "__ic10.to.low";
constexpr const char *IC10FromLowName = "__ic10.from.low";

/// The entry function is `main`. It starts at line 0, never returns to a
/// caller, and its frame has a fixed address.
bool isIC10EntryFunction(const Function &F);

FunctionPass *createIC10ISelDagLegacyPass(IC10TargetMachine &TM);
ModulePass *createIC10DeviceCallsPass();
FunctionPass *createIC10OverflowChecksPass();
FunctionPass *createIC10PortBranchesPass();
FunctionPass *createIC10WidenBooleansPass();

void initializeIC10AsmPrinterPass(PassRegistry &);
void initializeIC10DAGToDAGISelLegacyPass(PassRegistry &);
void initializeIC10DeviceCallsPass(PassRegistry &);
void initializeIC10OverflowChecksPass(PassRegistry &);
void initializeIC10PortBranchesPass(PassRegistry &);
void initializeIC10WidenBooleansPass(PassRegistry &);
} // namespace llvm

#endif
