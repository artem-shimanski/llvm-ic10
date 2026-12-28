//===- IC10.cpp -----------------------------------------------------------===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ABIInfoImpl.h"
#include "TargetInfo.h"

using namespace clang;
using namespace clang::CodeGen;

namespace {
class IC10TargetCodeGenInfo : public TargetCodeGenInfo {
public:
  IC10TargetCodeGenInfo(CodeGenTypes &CGT)
      : TargetCodeGenInfo(std::make_unique<DefaultABIInfo>(CGT)) {}
};
} // namespace

std::unique_ptr<TargetCodeGenInfo>
CodeGen::createIC10TargetCodeGenInfo(CodeGenModule &CGM) {
  return std::make_unique<IC10TargetCodeGenInfo>(CGM.getTypes());
}
