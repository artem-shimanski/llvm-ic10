//===-- IC10TargetInfo.h - IC10 target -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_IC10_TARGETINFO_IC10TARGETINFO_H
#define LLVM_LIB_TARGET_IC10_TARGETINFO_IC10TARGETINFO_H

namespace llvm {
class Target;
Target &getTheIC10Target();
} // namespace llvm

#endif
