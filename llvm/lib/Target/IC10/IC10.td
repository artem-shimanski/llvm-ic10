//===-- IC10.td - IC10 target description --------------------------------===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"

include "IC10RegisterInfo.td"
include "IC10CallingConv.td"
include "IC10InstrInfo.td"

defm : RemapAllTargetPseudoPointerOperands<GPR>;

def IC10InstrInfo : InstrInfo;

def : ProcessorModel<"generic", NoSchedModel, []>;

def IC10InstPrinter : AsmWriter {
  string AsmWriterClassName = "InstPrinter";
  bit isMCAsmWriter = 1;
}

def IC10 : Target {
  let InstructionSet = IC10InstrInfo;
  let AssemblyWriters = [IC10InstPrinter];
}
