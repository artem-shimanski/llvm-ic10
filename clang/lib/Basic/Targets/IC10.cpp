//===--- IC10.cpp - Implement IC10 target feature support -----------------===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "clang/Basic/MacroBuilder.h"

using namespace clang;
using namespace clang::targets;

const char *const IC10TargetInfo::GCCRegNames[] = {
    "r0",  "r1",  "r2",  "r3",  "r4",  "r5",  "r6",  "r7",  "r8",
    "r9",  "r10", "r11", "r12", "r13", "r14", "r15", "sp",  "ra"};

IC10TargetInfo::IC10TargetInfo(const llvm::Triple &Triple,
                               const TargetOptions &)
    : TargetInfo(Triple) {
  resetDataLayout();
  // An address selects a whole cell, so no type needs alignment.
  PointerAlign = IntAlign = LongAlign = LongLongAlign = 8;
  ShortAlign = FloatAlign = DoubleAlign = LongDoubleAlign = 8;
  SuitableAlign = 8;
  SizeType = UnsignedInt;
  PtrDiffType = IntPtrType = SignedInt;
  TLSSupported = false;
}

void IC10TargetInfo::getTargetDefines(const LangOptions &Opts,
                                      MacroBuilder &Builder) const {
  Builder.defineMacro("__ic10__");
}

ArrayRef<const char *> IC10TargetInfo::getGCCRegNames() const {
  return llvm::ArrayRef(GCCRegNames);
}

void IC10TargetInfo::adjust(DiagnosticsEngine &Diags, LangOptions &Opts,
                            const TargetInfo *Aux) {
  TargetInfo::adjust(Diags, Opts, Aux);
  // The chip runs one thread without a runtime library, whatever the driver
  // assumes for an unknown system.
  Opts.MathErrno = false;
  Opts.Exceptions = false;
  Opts.CXXExceptions = false;
  Opts.ThreadsafeStatics = false;
  // Type descriptions would take a good part of the memory.
  Opts.RTTI = false;
  Opts.RTTIData = false;
}
