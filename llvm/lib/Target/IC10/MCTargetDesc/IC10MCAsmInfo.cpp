//===-- IC10MCAsmInfo.cpp - IC10 asm properties -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10MCAsmInfo.h"

using namespace llvm;

IC10MCAsmInfo::IC10MCAsmInfo(const Triple &TT, const MCTargetOptions &Options)
    : MCAsmInfoELF(Options) {
  CommentString = "#";
  // The chip accepts instructions only: no directives of any kind.
  HasSingleParameterDotFile = false;
  HasDotTypeDotSizeDirective = false;
  SupportsDebugInformation = false;
}
