//===-- IC10InstrInfo.td - IC10 instructions -----------------------------===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Nodes
//===----------------------------------------------------------------------===//

def SDT_CallSeqStart : SDCallSeqStart<[SDTCisVT<0, i32>, SDTCisVT<1, i32>]>;
def SDT_CallSeqEnd : SDCallSeqEnd<[SDTCisVT<0, i32>, SDTCisVT<1, i32>]>;
def callseq_start : SDNode<"ISD::CALLSEQ_START", SDT_CallSeqStart,
                           [SDNPHasChain, SDNPOutGlue]>;
def callseq_end : SDNode<"ISD::CALLSEQ_END", SDT_CallSeqEnd,
                         [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue]>;

def SDT_FPBin : SDTypeProfile<1, 2, [SDTCisVT<0, f64>, SDTCisVT<1, f64>,
                                     SDTCisVT<2, f64>]>;
def SDT_BrCC : SDTypeProfile<0, 4, [SDTCisSameAs<0, 1>, SDTCisVT<2, i32>,
                                    SDTCisVT<3, OtherVT>]>;

def SDT_Mem : SDTypeProfile<0, 3, [SDTCisVT<0, i32>, SDTCisVT<1, i32>,
                                   SDTCisVT<2, i32>]>;

def ic10_call : SDNode<"IC10ISD::CALL", SDTypeProfile<0, -1, [SDTCisVT<0, i32>]>,
                       [SDNPHasChain, SDNPOutGlue, SDNPOptInGlue, SDNPVariadic]>;
def ic10_ret : SDNode<"IC10ISD::RET", SDTNone,
                      [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;
// The address of a global.
def ic10_wrapper : SDNode<"IC10ISD::WRAPPER", SDTIntUnaryOp>;
// Reinterpret a double that is known to hold an in-range integer.
def ic10_f2i : SDNode<"IC10ISD::F2I",
                      SDTypeProfile<1, 1, [SDTCisVT<0, i32>, SDTCisVT<1, f64>]>>;
// Remainder that is never negative for a positive divisor.
def ic10_mod : SDNode<"IC10ISD::MOD", SDT_FPBin>;
def ic10_sll : SDNode<"IC10ISD::SLL", SDT_FPBin>;
def ic10_srl : SDNode<"IC10ISD::SRL", SDT_FPBin>;
def fexp : SDNode<"ISD::FEXP", SDTFPUnaryOp>;
def flog : SDNode<"ISD::FLOG", SDTFPUnaryOp>;
// Destination, source, size in bytes.
def ic10_memcpy : SDNode<"IC10ISD::MEMCPY", SDT_Mem,
                         [SDNPHasChain, SDNPMayLoad, SDNPMayStore]>;
// Destination, byte value, size in bytes.
def ic10_memset : SDNode<"IC10ISD::MEMSET", SDT_Mem,
                         [SDNPHasChain, SDNPMayStore]>;
// Value, minimum, maximum. Only for constant limits in the right order: the game
// may treat others as an error.
def ic10_clamp : SDNode<"IC10ISD::CLAMP",
                        SDTypeProfile<1, 3, [SDTCisSameAs<0, 1>,
                                             SDTCisSameAs<0, 2>,
                                             SDTCisSameAs<0, 3>]>>;
def ic10_br_cc : SDNode<"IC10ISD::BR_CC", SDT_BrCC, [SDNPHasChain]>;

//===----------------------------------------------------------------------===//
// Operands
//===----------------------------------------------------------------------===//

// Almost every source operand of the chip is a register or a number.
def VAL : RegisterOperand<GPR> {
  let OperandNamespace = "IC10";
  let OperandType = "OPERAND_VALUE";
}
def brtarget : Operand<OtherVT>;
def calltarget : RegisterOperand<GPR> {
  let OperandNamespace = "IC10";
  let OperandType = "OPERAND_VALUE";
}

def vi32 : ComplexPattern<i32, 1, "selectValue">;
def vf64 : ComplexPattern<f64, 1, "selectValue">;
def vf32 : ComplexPattern<f32, 1, "selectValue">;
def addr : ComplexPattern<i32, 2, "selectAddr">;

//===----------------------------------------------------------------------===//
// Instruction classes
//===----------------------------------------------------------------------===//

class IC10Inst<dag outs, dag ins, string asm> : Instruction {
  let Namespace = "IC10";
  let OutOperandList = outs;
  let InOperandList = ins;
  let AsmString = asm;
  let Pattern = [];
  let Size = 1; // Sizes count lines.
  let hasSideEffects = 0;
  let mayLoad = 0;
  let mayStore = 0;
}

class Pseudo<dag outs, dag ins> : IC10Inst<outs, ins, ""> {
  let isPseudo = 1;
}

class Unary<string op>
    : IC10Inst<(outs GPR:$rd), (ins VAL:$a), op#" $rd $a">;
class Binary<string op>
    : IC10Inst<(outs GPR:$rd), (ins VAL:$a, VAL:$b), op#" $rd $a $b">;
class Ternary<string op>
    : IC10Inst<(outs GPR:$rd), (ins VAL:$a, VAL:$b, VAL:$c),
               op#" $rd $a $b $c">;

//===----------------------------------------------------------------------===//
// Instructions
//===----------------------------------------------------------------------===//

def MOVE : Unary<"move">;
let isReMaterializable = 1, isAsCheapAsAMove = 1, isMoveImm = 1 in
def MOVEI : IC10Inst<(outs GPR:$rd), (ins VAL:$a), "move $rd $a">;

let isCommutable = 1 in {
  def ADD : Binary<"add">;
  def MUL : Binary<"mul">;
  def AND : Binary<"and">;
  def OR  : Binary<"or">;
  def XOR : Binary<"xor">;
  def NOR : Binary<"nor">;
  def MIN : Binary<"min">;
  def MAX : Binary<"max">;
}
def SUB : Binary<"sub">;
def DIV : Binary<"div">;
def MOD : Binary<"mod">;
def POW : Binary<"pow">;
def ATAN2 : Binary<"atan2">;
def SLL : Binary<"sll">;
def SRL : Binary<"srl">;
def SRA : Binary<"sra">;

foreach op = ["abs", "sqrt", "exp", "log", "floor", "ceil", "round", "trunc",
              "sin", "cos", "tan", "asin", "acos", "atan", "not"] in
  def !toupper(op) : Unary<op>;

foreach cc = ["eq", "ne", "lt", "le", "gt", "ge"] in
  def S#!toupper(cc) : Binary<"s"#cc>;
// Not SNAN, which is a macro of <math.h>.
def ISNAN : Unary<"snan">;
def ISNOTNAN : Unary<"snanz">;
def SELECT : Ternary<"select">;
def CLAMP : Ternary<"clamp">;

// Stack memory. $off is folded into the address when $base is a frame index.
let mayLoad = 1 in
def GET : IC10Inst<(outs GPR:$rd), (ins VAL:$base, i32imm:$off),
                   "get $rd db $base">;
let mayStore = 1 in
def POKE : IC10Inst<(outs), (ins VAL:$base, i32imm:$off, VAL:$v),
                    "poke $base $v">;
def LEA : IC10Inst<(outs GPR:$rd), (ins VAL:$base, i32imm:$off),
                   "add $rd $base $off">;

let Defs = [SP], Uses = [SP], mayStore = 1 in
def PUSH : IC10Inst<(outs), (ins VAL:$a), "push $a">;
let Defs = [SP], Uses = [SP], mayLoad = 1 in
def POP : IC10Inst<(outs GPR:$rd), (ins), "pop $rd">;

let isBranch = 1, isTerminator = 1 in {
  let isBarrier = 1 in
  def J : IC10Inst<(outs), (ins brtarget:$t), "j $t">;
  // At most two lines, see IC10::CC. A copy of a branch in place of a jump to it
  // saves time, which does not count here, and takes one more line.
  let Size = 2, isNotDuplicable = 1 in
  def BCC : IC10Inst<(outs), (ins VAL:$a, VAL:$b, i32imm:$cc, brtarget:$t),
                     "b.$cc $a $b $t">;
}

let isCall = 1, Defs = [RA], Uses = [SP] in
def JAL : IC10Inst<(outs), (ins calltarget:$t, variable_ops), "jal $t">;

let isReturn = 1, isTerminator = 1, isBarrier = 1 in {
  let Uses = [RA] in
  def RET : IC10Inst<(outs), (ins variable_ops), "j ra">;
  // The entry function idles instead of running past its last line.
  let Size = 2 in
  def RETMAIN : IC10Inst<(outs), (ins variable_ops), "yield">;
}
let isTerminator = 1, isBarrier = 1, hasSideEffects = 1, Size = 2 in
def TRAP : IC10Inst<(outs), (ins), "yield">;

// Loops over cells, expanded after instruction selection.
let usesCustomInserter = 1, mayStore = 1 in {
  let mayLoad = 1 in
  def MEMCPY : Pseudo<(outs), (ins GPR:$dst, GPR:$src, VAL:$size)>;
  def MEMSET : Pseudo<(outs), (ins GPR:$dst, VAL:$v, VAL:$size)>;
}

let Defs = [SP], Uses = [SP] in {
  def ADJCALLSTACKDOWN : Pseudo<(outs), (ins i32imm:$a, i32imm:$b)>;
  def ADJCALLSTACKUP : Pseudo<(outs), (ins i32imm:$a, i32imm:$b)>;
}

//===----------------------------------------------------------------------===//
// Patterns
//===----------------------------------------------------------------------===//

def : Pat<(callseq_start timm:$a, timm:$b),
          (ADJCALLSTACKDOWN timm:$a, timm:$b)>;
def : Pat<(callseq_end timm:$a, timm:$b), (ADJCALLSTACKUP timm:$a, timm:$b)>;

class UnPat<SDPatternOperator op, ValueType vt, ComplexPattern v, Instruction I>
    : Pat<(vt (op (v vt:$a))), (I $a)>;
class BinPat<SDPatternOperator op, ValueType vt, ComplexPattern v,
             Instruction I>
    : Pat<(vt (op (v vt:$a), (v vt:$b))), (I $a, $b)>;

class ClampPat<ValueType vt, ComplexPattern v>
    : Pat<(vt (ic10_clamp (v vt:$a), (v vt:$b), (v vt:$c))),
          (CLAMP $a, $b, $c)>;

// Condition codes that leave the NaN case open.
multiclass CmpPats<ValueType vt, ComplexPattern v> {
  def : Pat<(i32 (seteq (v vt:$a), (v vt:$b))), (SEQ $a, $b)>;
  def : Pat<(i32 (setne (v vt:$a), (v vt:$b))), (SNE $a, $b)>;
  def : Pat<(i32 (setlt (v vt:$a), (v vt:$b))), (SLT $a, $b)>;
  def : Pat<(i32 (setle (v vt:$a), (v vt:$b))), (SLE $a, $b)>;
  def : Pat<(i32 (setgt (v vt:$a), (v vt:$b))), (SGT $a, $b)>;
  def : Pat<(i32 (setge (v vt:$a), (v vt:$b))), (SGE $a, $b)>;
}

// float is evaluated in double precision: the chip has no other format.
multiclass FPPats<ValueType vt, ComplexPattern v> {
  def : BinPat<fadd, vt, v, ADD>;
  def : BinPat<fsub, vt, v, SUB>;
  def : BinPat<fmul, vt, v, MUL>;
  def : BinPat<fdiv, vt, v, DIV>;
  def : BinPat<fpow, vt, v, POW>;
  def : BinPat<fatan2, vt, v, ATAN2>;
  def : BinPat<fminimum, vt, v, MIN>;
  def : BinPat<fmaximum, vt, v, MAX>;
  def : UnPat<fabs, vt, v, ABS>;
  def : UnPat<fsqrt, vt, v, SQRT>;
  def : UnPat<fexp, vt, v, EXP>;
  def : UnPat<flog, vt, v, LOG>;
  def : UnPat<ffloor, vt, v, FLOOR>;
  def : UnPat<fceil, vt, v, CEIL>;
  def : UnPat<ftrunc, vt, v, TRUNC>;
  def : UnPat<froundeven, vt, v, ROUND>;
  def : UnPat<frint, vt, v, ROUND>;
  def : UnPat<fnearbyint, vt, v, ROUND>;
  def : UnPat<fsin, vt, v, SIN>;
  def : UnPat<fcos, vt, v, COS>;
  def : UnPat<ftan, vt, v, TAN>;
  def : UnPat<fasin, vt, v, ASIN>;
  def : UnPat<facos, vt, v, ACOS>;
  def : UnPat<fatan, vt, v, ATAN>;
  def : Pat<(vt (fneg (v vt:$a))), (MUL $a, (i32 -1))>;

  def : Pat<(i32 (setoeq (v vt:$a), (v vt:$b))), (SEQ $a, $b)>;
  def : Pat<(i32 (setune (v vt:$a), (v vt:$b))), (SNE $a, $b)>;
  def : Pat<(i32 (setolt (v vt:$a), (v vt:$b))), (SLT $a, $b)>;
  def : Pat<(i32 (setole (v vt:$a), (v vt:$b))), (SLE $a, $b)>;
  def : Pat<(i32 (setogt (v vt:$a), (v vt:$b))), (SGT $a, $b)>;
  def : Pat<(i32 (setoge (v vt:$a), (v vt:$b))), (SGE $a, $b)>;
  // Before the patterns with two operands, which count as more specific.
  let AddedComplexity = 100 in {
    def : Pat<(i32 (setuo vt:$a, vt:$a)), (ISNAN VAL:$a)>;
    def : Pat<(i32 (seto vt:$a, vt:$a)), (ISNOTNAN VAL:$a)>;
  }
  def : Pat<(i32 (setuo (v vt:$a), (v vt:$b))), (OR (ISNAN $a), (ISNAN $b))>;
  def : Pat<(i32 (seto (v vt:$a), (v vt:$b))), (AND (ISNOTNAN $a), (ISNOTNAN $b))>;
  def : Pat<(i32 (setone (v vt:$a), (v vt:$b))),
            (OR (SLT $a, $b), (SGT $a, $b))>;
  def : Pat<(i32 (setueq (v vt:$a), (v vt:$b))),
            (SEQ (OR (SLT $a, $b), (SGT $a, $b)), (i32 0))>;
  defm : CmpPats<vt, v>;

  // "Not less" and the like, true for NaN. A select swaps its arms instead.
  foreach p = [[setult, SGE], [setule, SGT], [setugt, SLE], [setuge, SLT]] in {
    def : Pat<(i32 (p[0] (v vt:$a), (v vt:$b))),
              (XOR (p[1] $a, $b), (i32 1))>;
    def : Pat<(vt (select (i32 (p[0] (v vt:$a), (v vt:$b))),
                          (v vt:$x), (v vt:$y))),
              (SELECT (p[1] $a, $b), $y, $x)>;
  }

  def : Pat<(vt (select (i32 (vi32 i32:$c)), (v vt:$a), (v vt:$b))),
            (SELECT $c, $a, $b)>;
  def : ClampPat<vt, v>;
}

defm : FPPats<f64, vf64>;
defm : FPPats<f32, vf32>;
defm : CmpPats<i32, vi32>;

def : BinPat<ic10_mod, f64, vf64, MOD>;
def : BinPat<ic10_sll, f64, vf64, SLL>;
def : BinPat<ic10_srl, f64, vf64, SRL>;

// Signed bit operations keep the signed value canonical.
def : BinPat<and, i32, vi32, AND>;
def : BinPat<or, i32, vi32, OR>;
def : BinPat<xor, i32, vi32, XOR>;
def : BinPat<sra, i32, vi32, SRA>;
def : BinPat<smin, i32, vi32, MIN>;
def : BinPat<smax, i32, vi32, MAX>;
def : ClampPat<i32, vi32>;
def : UnPat<abs, i32, vi32, ABS>;
def : BinPat<ptradd, i32, vi32, ADD>;
def : Pat<(i32 (xor (vi32 i32:$a), -1)), (NOT $a)>;
def : Pat<(i32 (select (i32 (vi32 i32:$c)), (vi32 i32:$a), (vi32 i32:$b))),
          (SELECT $c, $a, $b)>;

def : Pat<(i32 (select (i32 (setne (vi32 i32:$c), 0)), (vi32 i32:$a),
                       (vi32 i32:$b))),
          (SELECT $c, $a, $b)>;
def : Pat<(i32 (select (i32 (seteq (vi32 i32:$c), 0)), (vi32 i32:$a),
                       (vi32 i32:$b))),
          (SELECT $c, $b, $a)>;

// Conversions that change the type but not the register contents.
def : Pat<(f64 (sint_to_fp i32:$a)), (COPY_TO_REGCLASS $a, GPR)>;
def : Pat<(f32 (sint_to_fp i32:$a)), (COPY_TO_REGCLASS $a, GPR)>;
def : Pat<(i32 (ic10_f2i f64:$a)), (COPY_TO_REGCLASS $a, GPR)>;
def : Pat<(f64 (fpextend f32:$a)), (COPY_TO_REGCLASS $a, GPR)>;
def : Pat<(f32 (fpround f64:$a)), (COPY_TO_REGCLASS $a, GPR)>;
def : Pat<(i32 (fp_to_sint (vf64 f64:$a))), (TRUNC $a)>;
def : Pat<(i32 (fp_to_sint (vf32 f32:$a))), (TRUNC $a)>;

foreach ty = [i32, f64, f32] in
  def : Pat<(ty (load (addr i32:$base, i32:$off))), (GET $base, $off)>;
foreach ld = [extloadi8, zextloadi8, extloadi16, zextloadi16] in
  def : Pat<(i32 (ld (addr i32:$base, i32:$off))), (GET $base, $off)>;
def : Pat<(store (vi32 i32:$v), (addr i32:$base, i32:$off)),
          (POKE $base, $off, $v)>;
def : Pat<(store (vf64 f64:$v), (addr i32:$base, i32:$off)),
          (POKE $base, $off, $v)>;
def : Pat<(store (vf32 f32:$v), (addr i32:$base, i32:$off)),
          (POKE $base, $off, $v)>;
// A narrow cell holds the zero-extended value.
def : Pat<(truncstorei8 (vi32 i32:$v), (addr i32:$base, i32:$off)),
          (POKE $base, $off, (AND $v, (i32 255)))>;
def : Pat<(truncstorei16 (vi32 i32:$v), (addr i32:$base, i32:$off)),
          (POKE $base, $off, (AND $v, (i32 65535)))>;

def : Pat<(ic10_memcpy i32:$dst, i32:$src, (vi32 i32:$size)),
          (MEMCPY $dst, $src, $size)>;
def : Pat<(ic10_memset i32:$dst, (vi32 i32:$v), (vi32 i32:$size)),
          (MEMSET $dst, $v, $size)>;

def : Pat<(br bb:$t), (J bb:$t)>;
def : Pat<(brcond (i32 (vi32 i32:$c)), bb:$t),
          (BCC $c, (i32 0), (i32 17), bb:$t)>; // NE | NoNaNs
def : Pat<(ic10_br_cc (vf64 f64:$a), (vf64 f64:$b), timm:$cc, bb:$t),
          (BCC $a, $b, timm:$cc, bb:$t)>;
def : Pat<(ic10_br_cc (vf32 f32:$a), (vf32 f32:$b), timm:$cc, bb:$t),
          (BCC $a, $b, timm:$cc, bb:$t)>;
def : Pat<(ic10_br_cc (vi32 i32:$a), (vi32 i32:$b), timm:$cc, bb:$t),
          (BCC $a, $b, timm:$cc, bb:$t)>;
def : Pat<(trap), (TRAP)>;
