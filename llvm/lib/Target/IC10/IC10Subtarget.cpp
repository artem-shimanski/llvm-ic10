//===-- IC10Subtarget.cpp - IC10 subtarget -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10Subtarget.h"
#include "IC10.h"
#include "IC10TargetMachine.h"

#define DEBUG_TYPE "ic10-subtarget"

#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "IC10GenSubtargetInfo.inc"

using namespace llvm;

IC10Subtarget::IC10Subtarget(const Triple &TT, StringRef CPU, StringRef FS,
                             const IC10TargetMachine &TM)
    : IC10GenSubtargetInfo(TT, CPU, /*TuneCPU=*/CPU, FS), InstrInfo(*this),
      TLInfo(TM, *this) {}
