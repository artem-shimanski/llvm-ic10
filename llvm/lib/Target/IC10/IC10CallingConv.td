//===-- IC10CallingConv.td - IC10 calling convention ---------------------===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// r0-r7 carry arguments and results and are clobbered by calls. r8-r15 are
// preserved. ra holds the return line, sp points at the first free cell.
def CC_IC10 : CallingConv<[
  CCIfType<[i1, i8, i16], CCPromoteToType<i32>>,
  CCIfType<[i32, f32, f64], CCAssignToReg<[R0, R1, R2, R3, R4, R5, R6, R7]>>
]>;

def RetCC_IC10 : CallingConv<[
  CCIfType<[i1, i8, i16], CCPromoteToType<i32>>,
  CCIfType<[i32, f32, f64], CCAssignToReg<[R0, R1, R2, R3, R4, R5, R6, R7]>>
]>;

def CSR_IC10 : CalleeSavedRegs<(sequence "R%u", 8, 15)>;
// The entry function never returns to a caller.
def CSR_None : CalleeSavedRegs<(add)>;
