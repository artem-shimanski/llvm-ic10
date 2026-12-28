//===-- IC10MCTargetDesc.cpp - IC10 MC descriptions -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10MCTargetDesc.h"
#include "IC10InstPrinter.h"
#include "IC10MCAsmInfo.h"
#include "TargetInfo/IC10TargetInfo.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

#define GET_INSTRINFO_MC_DESC
#include "IC10GenInstrInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "IC10GenSubtargetInfo.inc"

#define GET_REGINFO_MC_DESC
#include "IC10GenRegisterInfo.inc"

static MCInstrInfo *createIC10MCInstrInfo() {
  MCInstrInfo *X = new MCInstrInfo();
  InitIC10MCInstrInfo(X);
  return X;
}

static MCRegisterInfo *createIC10MCRegisterInfo(const Triple &TT) {
  MCRegisterInfo *X = new MCRegisterInfo();
  InitIC10MCRegisterInfo(X, IC10::RA);
  return X;
}

static MCSubtargetInfo *createIC10MCSubtargetInfo(const Triple &TT,
                                                  StringRef CPU, StringRef FS) {
  if (CPU.empty())
    CPU = "generic";
  return createIC10MCSubtargetInfoImpl(TT, CPU, /*TuneCPU=*/CPU, FS);
}

static MCInstPrinter *createIC10MCInstPrinter(const Triple &TT,
                                              unsigned SyntaxVariant,
                                              const MCAsmInfo &MAI,
                                              const MCInstrInfo &MII,
                                              const MCRegisterInfo &MRI) {
  return new IC10InstPrinter(MAI, MII, MRI);
}

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void LLVMInitializeIC10TargetMC() {
  Target &T = getTheIC10Target();
  RegisterMCAsmInfo<IC10MCAsmInfo> X(T);
  TargetRegistry::RegisterMCInstrInfo(T, createIC10MCInstrInfo);
  TargetRegistry::RegisterMCRegInfo(T, createIC10MCRegisterInfo);
  TargetRegistry::RegisterMCSubtargetInfo(T, createIC10MCSubtargetInfo);
  TargetRegistry::RegisterMCInstPrinter(T, createIC10MCInstPrinter);
}
