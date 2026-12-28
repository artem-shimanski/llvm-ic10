//===-- IC10RegisterInfo.td - IC10 registers -----------------------------===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

class IC10Reg<bits<5> num, string n> : Register<n> {
  let HWEncoding{4-0} = num;
  let Namespace = "IC10";
}

foreach i = 0-15 in
  def R#i : IC10Reg<i, "r"#i>, DwarfRegNum<[i]>;
def SP : IC10Reg<16, "sp">, DwarfRegNum<[16]>;
def RA : IC10Reg<17, "ra">, DwarfRegNum<[17]>;

// Every register is one double. Integers live there as their exact signed
// value, so int and float types share the class. A spilled register takes one
// stack cell, hence the 8-bit spill size: one address unit is one cell.
def GPR : RegisterClass<"IC10", [f64, i32, f32], 64,
                        (add (sequence "R%u", 0, 15), SP, RA)> {
  let RegInfos = RegInfoByHwMode<[DefaultMode], [RegInfo<64, 8, 8>]>;
}
