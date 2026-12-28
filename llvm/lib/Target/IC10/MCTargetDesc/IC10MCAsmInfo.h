//===-- IC10MCAsmInfo.h - IC10 asm properties -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_IC10_MCTARGETDESC_IC10MCASMINFO_H
#define LLVM_LIB_TARGET_IC10_MCTARGETDESC_IC10MCASMINFO_H

#include "llvm/MC/MCAsmInfoELF.h"

namespace llvm {
class Triple;

class IC10MCAsmInfo : public MCAsmInfoELF {
public:
  explicit IC10MCAsmInfo(const Triple &TT, const MCTargetOptions &Options);
};
} // namespace llvm

#endif
