//===-- IC10TargetInfo.cpp - IC10 target registration -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TargetInfo/IC10TargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

Target &llvm::getTheIC10Target() {
  static Target TheIC10Target;
  return TheIC10Target;
}

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void
LLVMInitializeIC10TargetInfo() {
  RegisterTarget<Triple::ic10> X(getTheIC10Target(), "ic10",
                                 "IC10 (Stationeers programmable chip)",
                                 "IC10");
}
