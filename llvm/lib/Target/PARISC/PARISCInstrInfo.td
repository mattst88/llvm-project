//===-- PARISCInstrInfo.td - PARISC Instruction Definitions -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "PARISCInstrFormats.td"

def simm21 : Operand<i32>, ImmLeaf<i32, [{return isInt<21>(Imm);}]> {
  let OperandType = "OPERAND_IMMEDIATE";
  // 21-bit assemble_21-scrambled immediate; an expression relocates as
  // R_PARISC_DIR21L (or TPREL21L / DLTIND21L).  Used by ldil/addil.
  let EncoderMethod = "getAssemble21OpValue";
  let DecoderMethod = "decodeAssemble21";
}
// Space-register selector at Inst[15:13]: the 3-bit space number is stored
// rotated as ((sr&3)<<1)|(sr>>2) (mtsp/mfsp).
def spacesel : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let EncoderMethod = "getSpaceSelectOpValue";
  let DecoderMethod = "decodeSpaceSelect";
  let PrintMethod = "printSpaceSel";
}
// The same field as a plain register operand, printed "%srN" (mtsp/mfsp).
def spacereg : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let EncoderMethod = "getSpaceSelectOpValue";
  let DecoderMethod = "decodeSpaceSelect";
  let PrintMethod = "printSpaceReg";
}

// Deposit merge/zero-fill flag: Inst[10] holds NOT z (0 for the ,z zero-fill
// form, 1 for the plain merge form).
def depnotz : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let EncoderMethod = "getDepNotZeroOpValue";
  let DecoderMethod = "decodeDepNotZero";
  let PrintMethod = "printDepZ";
}
// Compare-condition completer already shifted into place at Inst[15:12] by the
// parser ((field<<13)|(f<<12)); the encoder un-shifts it back into the field.
// The compare-condition completer, as the parser packs it: the condition
// field and its sense where the instruction holds them, and PA2.0's doubleword
// bit at 4.  The record slices it, so there is no encoder method.
def condimm : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printAluCond";
}
// Sub-opcode fields the assembler carries for the encodings it shares between
// several mnemonics.
def cacheop : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printCacheOp";
}
def tlbinsertop : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printTlbInsertOp";
}
def probeop : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printProbeOp";
}
def indexedloadop : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printIndexedLoadOp";
}
// Short load/store sub-opcode field, printed as the mnemonic and completer.
def shortmemop : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printShortMemOp";
}
// Register/register ALU sub-opcode, printed as the mnemonic.
def alusubop : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printAluSubop";
}
// Extract/deposit/shift condition completer, printed as the ",cond" suffix.
def extractcond : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printExtractCond";
}
// extrd,u vs extrd,s.
def signcompleter : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printSignedCompleter";
}
// Branch-on-bit condition completer: bit 0 is ">=" (bit 15 of the word),
// bit 1 the doubleword "*" (bit 13).
def bbcond : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printBbCond";
}
// Branch nullify completer, printed as ",n".
def nullifyflag : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printNullify";
}
// movb/movib condition completer.
def movbcond : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printMovbCond";
}
// PARISCISD::RET_GLUE
def SDT_PARISCRet : SDTypeProfile<0, -1, []>;
def retglue : SDNode<"PARISCISD::RET_GLUE", SDT_PARISCRet,
    [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;
// PARISCISD::TLSTP -- read thread pointer from %cr27.
def SDT_PARISC_TLSTP : SDTypeProfile<1, 0, [SDTCisVT<0, i32>]>;
// xmpyu: two f32 operands (each an integer in the FP register's low half) ->
// f64 holding the 64-bit unsigned product.
def SDT_PARISCxmpyu : SDTypeProfile<1, 2,
    [SDTCisVT<0, f64>, SDTCisVT<1, f32>, SDTCisVT<2, f32>]>;
//===----------------------------------------------------------------------===//
// Call-sequence markers.
//===----------------------------------------------------------------------===//

def SDT_PARISCCallSeqStart : SDCallSeqStart<[SDTCisVT<0, i32>,
                                             SDTCisVT<1, i32>]>;
def SDT_PARISCCallSeqEnd   : SDCallSeqEnd<[SDTCisVT<0, i32>,
                                           SDTCisVT<1, i32>]>;

def callseq_start : SDNode<"ISD::CALLSEQ_START", SDT_PARISCCallSeqStart,
                           [SDNPHasChain, SDNPOutGlue]>;
def callseq_end   : SDNode<"ISD::CALLSEQ_END", SDT_PARISCCallSeqEnd,
                           [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue]>;

//===----------------------------------------------------------------------===//
// Call-frame pseudos (required by PrologEpilogInserter)
//===----------------------------------------------------------------------===//

let Defs = [R30], Uses = [R30] in {
def ADJCALLSTACKDOWN : Pseudo<(outs), (ins i32imm:$amt1, i32imm:$amt2),
    "#ADJCALLSTACKDOWN $amt1, $amt2",
    [(callseq_start timm:$amt1, timm:$amt2)]>;

def ADJCALLSTACKUP : Pseudo<(outs), (ins i32imm:$amt1, i32imm:$amt2),
    "#ADJCALLSTACKUP $amt1, $amt2",
    [(callseq_end timm:$amt1, timm:$amt2)]>;
}

// A setcc without a branch, as gcc's: a compare-and-clear of $dst that
// nullifies the ldi of the true value $t after it.  $cond is the cmpclr
// (cmpiclr for PARISC_ICLR_SETI, whose $a is an 11-bit immediate) condition
// under which the ldi is skipped.  They are kept whole until the AsmPrinter so
// nothing separates the pair or takes one half into a delay slot.
// The _D forms are the doubleword ones of the wide target.
multiclass CompareClearPseudos<RegisterClass RC, string D> {
def CLR_SETI#D : PARISCInst<(outs RC:$dst),
    (ins RC:$a, RC:$b, i32imm:$t, i32imm:$cond), "", []>;
def ICLR_SETI#D : PARISCInst<(outs RC:$dst),
    (ins i32imm:$a, RC:$b, i32imm:$t, i32imm:$cond), "", []>;

// x op (a CC b ? y : 0) the same way: the compare-and-clear, of %r0,
// nullifies `$op $x, $y, $dst` ($op an ADD, SUB, OR or XOR opcode), or
// `ldo $k($x), $dst`, leaving $x.
let Constraints = "$dst = $x" in {
let Defs = [CARRY] in {
def CLR_ALU#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, RC:$a, RC:$b, RC:$y, i32imm:$cond, i32imm:$op), "", []>;
def ICLR_ALU#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, i32imm:$a, RC:$b, RC:$y, i32imm:$cond, i32imm:$op), "", []>;
}
def CLR_LDO#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, RC:$a, RC:$b, i32imm:$k, i32imm:$cond), "", []>;
def ICLR_LDO#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, i32imm:$a, RC:$b, i32imm:$k, i32imm:$cond), "", []>;
}
}
let isCodeGenOnly = 1, isPseudo = 1, Size = 8, hasSideEffects = 0,
    mayLoad = 0, mayStore = 0 in {
defm PARISC_ : CompareClearPseudos<GPRC, "">;
defm PARISC_ : CompareClearPseudos<GPRC64, "_D">;
}
// The same clobber marker, at the point a returning longjmp re-enters.  That
// one is not a branch and must not be a terminator: it is the *first*
// instruction of the landing block, which goes on to compute the return value
// and branch away.
let isCodeGenOnly = 1, hasSideEffects = 1, hasNoSchedulingInfo = 1 in
def EH_SJLJ_CLOBBER : PARISCInst<(outs), (ins), "", []> {
  let Inst = 0;
}
//===----------------------------------------------------------------------===//
// NOP
//===----------------------------------------------------------------------===//

// or %r0,%r0,%r0 -- canonical NOP encoding
def NOP : PARISCInst<(outs), (ins), "nop", []> {
  let Inst = 0x08000240;
  let hasSideEffects = 0;
}
// copy src, dst  (PA-RISC alias for or src, %r0, dst)
def COPY_I32 : PARISCInst<(outs GPRC:$dst), (ins GPRC:$src),
    "copy\t$src, $dst", []> {
  bits<5> dst;
  bits<5> src;
  let Inst{31-26} = 0b000010;   // 0x02 (or src, %r0, dst)
  let Inst{25-21} = 0;
  let Inst{20-16} = src;
  let Inst{11-6}  = 0b001001;   // 0x09 = or
  let Inst{4-0}   = dst;
  let isAsCheapAsAMove = 1;
  let hasSideEffects = 0;
  let Inst{15-12} = 0; let Inst{5} = 0;
}
// Narrow mode returns with bv,n %r0(%r2); wide mode (hppa64) with bve,n (%r2).
def IsWide  : Predicate<"Subtarget->isWide()">;
def NotWide : Predicate<"!Subtarget->isWide()">;
def HasPA20Insns : Predicate<"Subtarget->hasPA20Insns()">;
let isReturn = 1, isBarrier = 1, isTerminator = 1, Uses = [R2] in {
def RET : PARISCInst<(outs), (ins), "bv,n\t%r0(%r2)", [(retglue)]> {
  let Inst = 0xe840c002;
  let Predicates = [NotWide];
}
// bve,n (%r2) -- the PA2.0-wide return.  It is the same encoding as the general
// bve,n with %r2 for a base, so leave the decoding to that one and keep this
// as the pattern ISel selects.
let isCodeGenOnly = 1 in
def RET64 : PARISCInst<(outs), (ins), "bve,n\t(%r2)", [(retglue)]> {
  let Inst = 0xe840d002;
  let Predicates = [IsWide];
}
}
// bve (%r2) -- the wide return with its delay slot executed, which the filler
// turns RET64 into when it has an instruction for the slot.
let isCodeGenOnly = 1, isReturn = 1, isBarrier = 1, isTerminator = 1,
    Uses = [R2], SchedRW = [WriteBranch] in
def RET64_NODE : PARISCInst<(outs), (ins), "bve\t(%r2)", []> {
  let Inst = 0xe840d000;
}
// bv %r0(%r2) -- return with delay slot executed (N=0).  The filler turns RET
// into it when it has an instruction for the slot.
def RET_NODE : PARISCInst<(outs), (ins), "bv\t%r0(%r2)", []> {
  let isReturn = 1;
  let isBarrier = 1;
  let isTerminator = 1;
  let Uses = [R2];
  let Inst = 0xe840c000;
}

// bv,n %r0($target) -- opcode 0x3a, base $target[25:21], sub-op 0xc000, nullify.
def BV : PARISCInst<(outs), (ins GPRC:$target),
    "bv,n\t%r0($target)", []> {
  bits<5> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target;
  let Inst{15} = 1;
  let Inst{14} = 1;             // 0xc000
  let Inst{13} = 0;             // ext[15:13]=110 (bv)
  let Inst{12} = 0;             // and bit 12 clear, which bve sets
  let Inst{1}  = 1;             // nullify
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  // No index register, and the reserved bits clear, as GNU as fixes them.
  let Inst{20-16} = 0; let Inst{11-2} = 0; let Inst{0} = 0;
}
// bv %r0($target) with no nullify (execute the delay slot) -- assembler.
// bv %r0($target) -- like BV but no nullify (delay slot runs).
def BV0 : PARISCInst<(outs), (ins GPRC:$target), "bv\t%r0($target)", []> {
  bits<5> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target;
  let Inst{15} = 1;
  let Inst{14} = 1;             // 0xc000
  let Inst{13} = 0;             // ext[15:13]=110 (bv)
  let Inst{12} = 0;             // and bit 12 clear, which bve sets
  let Inst{1}  = 0;             // no nullify
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  let Inst{20-16} = 0; let Inst{11-2} = 0; let Inst{0} = 0;
}
// The word divides and remainders select to these, and the custom inserter
// moves the operands into place around a BL_MILLI_DIV(_W, _LONG).
class MilliDiv<SDNode op> : PARISCInst<(outs GPRC:$dst), (ins GPRC:$a, GPRC:$b),
    "", [(set GPRC:$dst, (op GPRC:$a, GPRC:$b))]> {
  let Inst = 0;
}
let isCodeGenOnly = 1, usesCustomInserter = 1 in {
def MILLI_SDIV : MilliDiv<sdiv>;
def MILLI_UDIV : MilliDiv<udiv>;
def MILLI_SREM : MilliDiv<srem>;
def MILLI_UREM : MilliDiv<urem>;
}
// Indirect call via register: blr %rN, %r2
// blr $target, %r2 -- opcode 0x3a, link %r2[25:21], index $target[20:16], 0x4000.
// blr,n nullifies the delay slot; only the assembler writes it.
class BLRbase<bit nul, string sfx>
    : PARISCInst<(outs), (ins GPRC:$target), "blr" # sfx # "\t$target, %r2",
                 []> {
  bits<5> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = 2;          // link %r2
  let Inst{20-16} = target;
  let Inst{15} = 0;
  let Inst{14} = 1;             // ext[15:13]=010 (blr)
  let Inst{13} = 0;
  let isCall = 1;
  let Defs = [R2, R31];
  let Inst{1} = nul;
  // Bit 0 set is one of the push/pop branch-target-stack forms.
  let Inst{0} = 0;
}
// bve ($base) -- the wide indirect branch, with the nullifying spelling beside
// it.  The link form below returns to %r2; this one does not return at all,
// which is how a wide-mode gateway or trap handler leaves.
class BVEbase<bit nul, string sfx>
    : PARISCInst<(outs), (ins GPRC:$base), "bve" # sfx # "\t($base)", []> {
  bits<5> base;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = base;
  let Inst{20-16} = 0b00000;
  let Inst{15-13} = 0b110;
  let Inst{12}    = 1;
  let Inst{11-2}  = 0;
  let Inst{1}     = nul;
  let Inst{0}     = 0;
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
}
def BVE   : BVEbase<0, "">;
def BVE_N : BVEbase<1, ",n">;
// bve,l ($base),%r2 -- Branch Vectored External and Link.  Indirect call to the
// 64-bit code address in $base, return address in %r2.  Used by wide-mode long
// indirect calls (through a function descriptor).
let isCodeGenOnly = 1 in
def BVE_L : PARISCInst<(outs), (ins GPRC:$base), "bve,l\t($base),%r2", []> {
  bits<5> base;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = base;
  let Inst{20-16} = 0b00000;
  let Inst{15-12} = 0b1111;
  let Inst{11-0}  = 0;
  let isCall = 1;
  let Defs = [R2, R31];
}
// blr $target, %r0 -- computed branch discarding the link (assembler only,
// e.g. the fault-vector dispatch `blr %r8,%r0`).
// blr $target, %r0 -- link discarded; index $target[20:16], 0x4000.
class BLR0base<bit nul, string sfx>
    : PARISCInst<(outs), (ins GPRC:$target), "blr" # sfx # "\t$target, %r0",
                 []> {
  bits<5> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = 0;          // link %r0 (discarded)
  let Inst{20-16} = target;
  let Inst{15} = 0;
  let Inst{14} = 1;             // ext[15:13]=010 (blr)
  let Inst{13} = 0;
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
  let Inst{1} = nul; let Inst{0} = 0;
}
// Register/register arithmetic-logical, opcode 0x02.  ext is the 6-bit
// sub-opcode in [11:6]; the condition [15:13] and f [12] fields are 0 for the
// plain forms.  The two sources sit in the b-field [25:21] and r-field [20:16].
// TableGen (-gen-emitter) fills those fields from the operands via the Inst{}
// bindings below, replacing the hand-written MCCodeEmitter cases.
//
// Commutative variant.  $r1 -> r-field, $r2 -> b-field, where GNU as puts
// them; the operation does not care, but the bytes then match.
let SchedRW = [WriteALU] in
class ALUrrC<string op, SDNode opnode, bits<6> ext>
    : PARISCInst<(outs GPRC:$rd), (ins GPRC:$r1, GPRC:$r2),
                 op # "\t$r1, $r2, $rd",
                 [(set i32:$rd, (opnode i32:$r1, i32:$r2))]> {
  bits<5> rd;
  bits<5> r1;
  bits<5> r2;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = 0;
  let Inst{12}    = 0;
  let Inst{11-6}  = ext;
  let Inst{5}     = 0;
  let Inst{4-0}   = rd;
}
// Non-commutative variant: $r1 -> r-field, $r2 -> b-field (e.g. sub computes
// $r1 - $r2, so the minuend must stay in the b-field).
let SchedRW = [WriteALU] in
class ALUrrN<string op, SDNode opnode, bits<6> ext>
    : PARISCInst<(outs GPRC:$rd), (ins GPRC:$r1, GPRC:$r2),
                 op # "\t$r1, $r2, $rd",
                 [(set i32:$rd, (opnode i32:$r1, i32:$r2))]> {
  bits<5> rd;
  bits<5> r1;
  bits<5> r2;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = 0;
  let Inst{12}    = 0;
  let Inst{11-6}  = ext;
  let Inst{5}     = 0;
  let Inst{4-0}   = rd;
}
// Non-commutative, assembler-only (no ISel pattern): $r1 -> r-field, $r2 ->
// b-field, same layout as ALUrrN.
let SchedRW = [WriteALU] in
class ALUrrNbare<string op, bits<6> ext>
    : PARISCInst<(outs GPRC:$rd), (ins GPRC:$r1, GPRC:$r2),
                 op # "\t$r1, $r2, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd;
  bits<5> r1;
  bits<5> r2;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = 0;
  let Inst{12}    = 0;
  let Inst{11-6}  = ext;
  let Inst{5}     = 0;
  let Inst{4-0}   = rd;
}
// PA-RISC updates the carry/borrow bits on every arithmetic add and subtract,
// not only on the forms written to make use of them, so each one has to say it
// writes CARRY.  Otherwise nothing stops a scheduler from placing an ordinary
// add between the two halves of a 64-bit one, where it destroys the carry the
// second half is waiting for.  The logical add (add,l), addil, uaddcm and the
// compare-and-branch and compare-and-clear instructions leave the bits alone;
// verified against qemu-hppa one instruction at a time.
let Defs = [CARRY] in
def ADD : ALUrrC<"add", add, 0x18>;
// Wide-mode 64-bit add.  In PA2.0 wide the ALU operates on full 64-bit
// registers; add,l (logical add, no overflow trap) implements LLVM's wrapping
// i64 add.  Same encoding as the 32-bit ALU op with ext = 0x28, but i64/GPRC64
// operands.  The i64 type is legal only in wide mode, so this is inert in
// narrow mode.  isCodeGenOnly: bit-identical to the assembler-only ADDL, so it
// must not enter the disassembler/asm-matcher tables.
let isCodeGenOnly = 1 in
def ADDL64 : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$r1, GPRC64:$r2),
                        "add,l\t$r1, $r2, $rd",
                        [(set i64:$rd, (add i64:$r1, i64:$r2))]> {
  bits<5> rd;
  bits<5> r1;
  bits<5> r2;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = 0;
  let Inst{12}    = 0;
  let Inst{11-6}  = 0x28;
  let Inst{5}     = 0;
  let Inst{4-0}   = rd;
}
// Wide-mode 64-bit sub/and/or/xor.  Same encodings as the 32-bit ALU ops (in
// wide mode they operate on the full 64-bit registers), GPRC64 operands, i64
// patterns.  isCodeGenOnly: bit-identical to the 32-bit forms.
let SchedRW = [WriteALU] in
class ALUrrC64<string op, SDNode opnode, bits<6> ext>
    : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$r1, GPRC64:$r2),
                 op # "\t$r1, $r2, $rd",
                 [(set i64:$rd, (opnode i64:$r1, i64:$r2))]> {
  bits<5> rd; bits<5> r1; bits<5> r2;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = 0;
  let Inst{12}    = 0;
  let Inst{11-6}  = ext;
  let Inst{5}     = 0;
  let Inst{4-0}   = rd;
  let isCodeGenOnly = 1;
}
let SchedRW = [WriteALU] in
class ALUrrN64<string op, SDPatternOperator opnode, bits<6> ext>
    : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$r1, GPRC64:$r2),
                 op # "\t$r1, $r2, $rd",
                 [(set i64:$rd, (opnode i64:$r1, i64:$r2))]> {
  bits<5> rd; bits<5> r1; bits<5> r2;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = 0;
  let Inst{12}    = 0;
  let Inst{11-6}  = ext;
  let Inst{5}     = 0;
  let Inst{4-0}   = rd;
  let isCodeGenOnly = 1;
}
let Defs = [CARRY] in
def SUB64 : ALUrrN64<"sub", sub, 0x10>;
def AND64 : ALUrrC64<"and", and, 0x08>;
def OR64  : ALUrrC64<"or",  or,  0x09>;
def XOR64 : ALUrrC64<"xor", xor, 0x0a>;
def ANDCM64  : ALUrrN64<"andcm",  null_frag, 0x00>;
def UADDCM64 : ALUrrN64<"uaddcm", null_frag, 0x26>;
// i32<->i64 conversion via extract-doubleword (extrd,s / extrd,u) of the low 32
// bits: source register (Inst[25:21]) into target (Inst[20:16]); the position
// (63) and length (32) are fixed, so only the register fields vary.  The fixed
// low half is 0x0fe0 (signed) / 0x0be0 (unsigned), read from gas.  Matches gcc's
// int<->long lowering (extrd,s/u rN,63,32,rM).
let SchedRW = [WriteShift] in
class EXTRD3263<string se, bits<16> fixed>
    : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$rs),
                 "extrd," # se # "\t$rs, 63, 32, $rd", []> {
  bits<5> rd;
  bits<5> rs;
  let Inst{31-26} = 0b110110;   // 0x36
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{15-0}  = fixed;
}
def SEXTD32 : EXTRD3263<"s", 0x0fe0>;
def ZEXTD32 : EXTRD3263<"u", 0x0be0>;
// Fixed-length sign-extends of the low 8/16 bits (for sub-word sextload), same
// pos=63 form; low half 0x0ff8 (len 8) / 0x0ff0 (len 16), read from gas.
let SchedRW = [WriteShift] in
class EXTRDs63<int len, bits<16> fixed>
    : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$rs),
                 "extrd,s\t$rs, 63, " # !cast<string>(len) # ", $rd", []> {
  bits<5> rd;
  bits<5> rs;
  let Inst{31-26} = 0b110110;
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{15-0}  = fixed;
}
def SEXTD8  : EXTRDs63<8,  0x0ff8>;
def SEXTD16 : EXTRDs63<16, 0x0ff0>;
//===----------------------------------------------------------------------===//
// Wide-mode constant i64 shifts via extract/deposit doubleword.
//   shl  N: depd,z  rs, 63-N, 64-N, rd   (deposit, zero-fill)
//   lshr N: extrd,u rs, 63-N, 64-N, rd
//   ashr N: extrd,s rs, 63-N, 64-N, rd
// Field encoding (derived from gas, see PARISCMCCodeEmitter): the 6-bit
// position feeds Inst{11}/Inst{9-5} (extrd uses pos, depd its complement); the
// length feeds Inst{12}/Inst{4-0}; Inst{10} selects signed extract.
//===----------------------------------------------------------------------===//
def extrdpos : Operand<i32> { let EncoderMethod = "getExtrdPos"; }
def depdpos  : Operand<i32> { let EncoderMethod = "getDepdPos"; }
def shlen6   : Operand<i32> { let EncoderMethod = "getShLen6"; }
let isCodeGenOnly = 1 in {
let SchedRW = [WriteShift] in
class EXTRD64<string se, bit sign>
    : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$rs, extrdpos:$pos, shlen6:$len),
                 "extrd," # se # "\t$rs, $pos, $len, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs; bits<6> pos; bits<6> len;
  let Inst{31-26} = 0b110110;   // 0x36
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{15-13} = 0;
  let Inst{12}    = len{5};
  let Inst{11}    = pos{5};
  let Inst{10}    = sign;
  let Inst{9-5}   = pos{4-0};
  let Inst{4-0}   = len{4-0};
}
def EXTRDU64 : EXTRD64<"u", 0>;
def EXTRDS64 : EXTRD64<"s", 1>;
// Variable-amount i64 shifts use the shift-amount register (SAR).  Encodings
// captured from gas (only the source/target register fields vary):
//   lshr: mtsar amt;   shrpd %r0, val, %sar, rd
//   ashr: mtsarcm amt; extrd,s val, %sar, 64, rd
//   shl:  mtsarcm amt; depd,z  val, %sar, 64, rd
// mtsarcm loads SAR with 63-amt (the complement the variable extrd/depd want).
let isCodeGenOnly = 1 in {
def MTSAR64 : PARISCInst<(outs), (ins GPRC64:$rs), "mtsar\t$rs", []> {
  let hasSideEffects = 0;
  bits<5> rs;
  let Inst = 0x01601840;
  let Inst{20-16} = rs;
  let Defs = [SAR];
}
def MTSARCM : PARISCInst<(outs), (ins GPRC64:$rs), "mtsarcm\t$rs", []> {
  let hasSideEffects = 0;
  bits<5> rs;
  let Inst = 0x016018c0;
  let Inst{20-16} = rs;
  let Defs = [SAR];
}
def SHRPD64 : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$rs),
                         "shrpd\t%r0, $rs, %sar, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs;
  let Inst = 0xd0000200;
  let Inst{25-21} = rs;
  let Inst{4-0}   = rd;
  let Uses = [SAR];
}
def EXTRDSV64 : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$rs),
                           "extrd,s\t$rs, %sar, 64, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs;
  let Inst = 0xd0001700;
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Uses = [SAR];
}
def DEPDZV64 : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$rs),
                          "depd,z\t$rs, %sar, 64, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs;
  let Inst = 0xd4000300;
  let Inst{25-21} = rd;
  let Inst{20-16} = rs;
  let Uses = [SAR];
}
}
def DEPDZ64 : PARISCInst<(outs GPRC64:$rd),
                         (ins GPRC64:$rs, depdpos:$pos, shlen6:$len),
                         "depd,z\t$rs, $pos, $len, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs; bits<6> pos; bits<6> len;
  let Inst{31-26} = 0b111100;   // 0x3c
  let Inst{25-21} = rd;
  let Inst{20-16} = rs;
  let Inst{15-13} = 0;
  let Inst{12}    = len{5};
  let Inst{11}    = pos{5};
  let Inst{10}    = 0;
  let Inst{9-5}   = pos{4-0};
  let Inst{4-0}   = len{4-0};
}
}
// Register ALU op with a compare-condition completer (assembler only).  The
// parser places the sources in the correct b/r fields, selects the sub-opcode
// (bits[11:6]), and supplies the condition bits ((field<<13)|(f<<12)).
let isCodeGenOnly = 1 in
def ALU_CC : PARISCInst<(outs GPRC:$rd),
    (ins GPRC:$rb, GPRC:$rr, alusubop:$subop, condimm:$cond),
    "$subop$cond\t$rr, $rb, $rd", []> {
  bits<5> rd;
  bits<5> rb;
  bits<5> rr;
  bits<6> subop;
  bits<16> cond;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = rb;
  let Inst{20-16} = rr;
  let Inst{15-12} = cond{15-12};
  let Inst{11-6}  = subop;
  // PA2.0's "*": the condition is evaluated over a doubleword.
  let Inst{5}     = cond{4};
  let Inst{4-0}   = rd;
}
// add that sets the carry bit -- used as the low-word of i64 additions.
let Defs = [CARRY] in
let isCodeGenOnly = 1 in def ADDCC : ALUrrC<"add", addc, 0x18>;
// addc -- add with carry in; high-word of i64 additions.
let Uses = [CARRY], Defs = [CARRY] in
def ADDWC : ALUrrC<"addc", adde, 0x1c>;
let Defs = [CARRY] in
def SUB : ALUrrN<"sub", sub, 0x10>;
// sub that sets the borrow bit.
let Defs = [CARRY] in
let isCodeGenOnly = 1 in def SUBCC : ALUrrN<"sub", subc, 0x10>;
// subb -- subtract with borrow; high-word of i64 subtractions.
let Uses = [CARRY], Defs = [CARRY] in
def SUBB : ALUrrN<"subb", sube, 0x14>;
def AND : ALUrrC<"and", and, 0x08>;
def OR  : ALUrrC<"or",  or,  0x09>;
def XOR : ALUrrC<"xor", xor, 0x0a>;
// ldil imm21, dst   -- loads upper 21 bits
def LDIL : PARISCInst<(outs GPRC:$rd), (ins simm21:$imm),
    "ldil\t$imm, $rd", []> {
  bits<5>  rd;
  bits<21> imm;
  let Inst{31-26} = 0b001000;   // 0x08
  let Inst{25-21} = rd;
  let Inst{20-0}  = imm;
}
// Wide-mode 64-bit ldo/ldil for materializing i64 constants.  Same encodings
// as the 32-bit forms (in wide mode they operate on and sign-extend into the
// full 64-bit register), but GPRC64 results.  isCodeGenOnly: bit-identical to
// LDO/LDIL, so they must not enter the disassembler/asm-matcher tables.
let isCodeGenOnly = 1 in {
def LDIL64 : PARISCInst<(outs GPRC64:$rd), (ins simm21:$imm),
    "ldil\t$imm, $rd", []> {
  let hasSideEffects = 0;
  bits<5>  rd;
  bits<21> imm;
  let Inst{31-26} = 0b001000;   // 0x08
  let Inst{25-21} = rd;
  let Inst{20-0}  = imm;
}
}
// addil imm21, base  -- r1 = base + (sext(imm21) << 11); result always in %r1
def ADDIL : PARISCInst<(outs), (ins simm21:$imm, GPRC:$base),
    "addil\t$imm, $base", []> {
  bits<21> imm;
  bits<5>  base;
  let Inst{31-26} = 0b001010;   // 0x0a
  let Inst{25-21} = base;
  let Inst{20-0}  = imm;
  let Defs = [R1];
  let hasSideEffects = 0;
}
// Generic control-register moves (assembler only).
def MTCTL : PARISCInst<(outs), (ins i32imm:$ct, GPRC:$rs),
    "mtctl\t$rs,%cr$ct", []> {
  bits<5> ct;
  bits<5> rs;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = ct;
  let Inst{20-16} = rs;
  let Inst{12-5}  = 0xC2;
  let Inst{15-13} = 0; let Inst{4-0} = 0;
}
// mfia rd -- the instruction address, which PA2.0 code reads to find itself.
def MFIA : PARISCInst<(outs GPRC:$rd), (ins), "mfia\t$rd", []> {
  bits<5> rd;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = 0;
  let Inst{20-16} = 0;
  let Inst{15-13} = 0;
  let Inst{12-5}  = 0xa5;
  let Inst{4-0}   = rd;
}
def MFCTL : PARISCInst<(outs GPRC:$rd), (ins i32imm:$ct),
    "mfctl\t%cr$ct,$rd", []> {
  bits<5> rd;
  bits<5> ct;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = ct;
  let Inst{11-5}  = 0x45;
  let Inst{4-0}   = rd;
  let Inst{20-12} = 0;
}
def MFCTL_W : PARISCInst<(outs GPRC:$rd), (ins i32imm:$ct),
    "mfctl,w\t%cr$ct,$rd", []> {
  bits<5> rd;
  bits<5> ct;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = ct;
  let Inst{14}    = 1;          // ,w (word)
  let Inst{11-5}  = 0x45;
  let Inst{4-0}   = rd;
  let Inst{20-15} = 0; let Inst{13-12} = 0;
}
// FP base-modify (opcode 0x09 word / 0x0b double, bit12 short form, store bit9,
// modify bit5).
// Bit 6 is the right half of a word register.
class FPShortM<bits<6> opc, bit pre, bit store, string asm, dag outs, dag ins>
    : PARISCInst<outs, ins, asm, []> {
  bits<6> fr; bits<5> b; bits<5> off;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = off;
  let Inst{13} = pre; let Inst{12} = 1; let Inst{11-10} = 0; let Inst{9} = store;
  let Inst{5} = 1; let Inst{8-7} = 0; let Inst{6} = fr{5};
  let Inst{4-0} = fr{4-0};
}
class FPDblM<bit pre, bit store, string asm, dag outs, dag ins>
    : FPShortM<0b001011, pre, store, asm, outs, ins>;
// FP indexed loads and stores (opcode 0x09 word / 0x0b double): index[20:16],
// 2-bit space[15:14], scale bit 13, store bit 9, modify bit 5.  Bit 6 is the
// right half of a word register and zero for a double.  Bits 11-10 are the
// cache hint, which only the FPIdxHint carriers name.
class FPIdx<bits<6> opc, bit store, bit scale, bit modify, bit word,
            string asm, dag outs, dag ins>
    : PARISCInst<outs, ins, asm, []> {
  bits<6> fr; bits<5> x; bits<2> s; bits<5> b;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let mayLoad = !not(store); let mayStore = store; let hasSideEffects = 0;
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = x;
  let Inst{15-14} = s; let Inst{13} = scale; let Inst{12-10} = 0;
  let Inst{9} = store; let Inst{8-7} = 0; let Inst{6} = !if(word, fr{5}, 0);
  let Inst{5} = modify; let Inst{4-0} = fr{4-0};
}
// shladd r1, sa, r2, t (and sh1add/sh2add/sh3add) -- shift r1 left by sa and
// add r2.  opcode 0x02, r2[25:21], r1[20:16], cond[15:13], sub-opcode
// (0x18+sa)[11:6], t[4:0].
// shladd/sh1-3add r1, sa, r2, t -- opcode 0x02, r2[25:21], r1[20:16], condition
// [15:12], sub-op (0x18 + sa) [11:6], d[5] (,* in PA2.0), t[4:0].
// Bits 11-10 are the add completer: 01 plain, 10 ,l (no carry out) and 11 ,tsv
// (trap on signed overflow).  The latter two are only written by hand, and
// print with the sh1addl/sh1addo spellings GNU as also takes.
class SHLADDbase<bits<2> kind, string sfx, RegisterClass RC = GPRC>
    : PARISCInst<(outs RC:$t),
                 (ins RC:$r1, i32imm:$sa, RC:$r2, condimm:$cond),
                 "sh${sa}add" # sfx # "$cond\t$r1, $r2, $t", []> {
  bits<5> t;
  bits<5> r1;
  bits<2> sa;
  bits<5> r2;
  bits<16> cond;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-12} = cond{15-12};
  let Inst{11-10} = kind;
  let Inst{9-8}   = 0b10;
  let Inst{7-6}   = sa;
  let Inst{5}     = cond{4};
  let Inst{4-0}   = t;
}
// In wide mode the addition is 64 bits whatever the d bit, which only chooses
// the width of the condition.  isCodeGenOnly: bit-identical to SHLADD_L.
let isCodeGenOnly = 1, SchedRW = [WriteALU] in
def SHLADD_L64 : SHLADDbase<0b10, "l", GPRC64>;
// The shifts of a pair for code generation, which rotates and funnel shifts
// select: shd (the PA 1.1 name of shrpw, which gas takes on both targets) and
// vshd for a word, and shrpd on doubleword registers.
let isCodeGenOnly = 1, hasSideEffects = 0, SchedRW = [WriteShift] in {
class ShiftPairCG<RegisterClass RC, dag pos, string asm>
    : PARISCInst<(outs RC:$t), !con((ins RC:$r1, RC:$r2), pos), asm, []> {
  bits<5> t; bits<5> r1; bits<5> r2;
  let Inst{31-26} = 0b110100;   // 0x34
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = 0;
  let Inst{4-0}   = t;
}
let Uses = [SAR] in {
def VSHDP : ShiftPairCG<GPRC, (ins), "vshd\t$r1, $r2, $t"> {
  let Inst{12-5} = 0;
}
def SHRPD64_SAR : ShiftPairCG<GPRC64, (ins), "shrpd\t$r1, $r2, %sar, $t"> {
  let Inst{12-10} = 0;
  let Inst{9}     = 1;
  let Inst{8-5}   = 0;
}
}
}
// syncdma -- synchronize DMA (fixed encoding).
def SYNCDMA : PARISCInst<(outs), (ins), "syncdma", []> { let Inst = 0x00100400; }
// TLB insert tag (idtlbt/iitlbt) -- opcode 0x01, `pte,prot`: prot[25:21],
// pte[20:16], $ext = data(bit12)+bit11.
let isCodeGenOnly = 1 in def TLB_INSERT_T : PARISCInst<(outs),
    (ins GPRC:$pte, GPRC:$prot, tlbinsertop:$ext),
    "$ext\t$pte, $prot", []> {
  bits<5> pte; bits<5> prot; bits<13> ext;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = prot;
  let Inst{20-16} = pte;
  let Inst{12-0}  = ext;
}
// dep, depi, depd and depdi for code generation: merge a register's low bits
// or a 5-bit immediate into a field of the target, which is also a source.
let isCodeGenOnly = 1, hasSideEffects = 0, SchedRW = [WriteShift],
    Constraints = "$src = $t" in {
class DepCG<dag ins, string asm> : PARISCInst<(outs GPRC:$t), ins, asm, []> {
  bits<5> t; bits<5> p; bits<5> len;
  let Inst{31-26} = 0b110101;   // 0x35
  let Inst{25-21} = t;
  let Inst{15-13} = 0;
  let Inst{11-10} = 0b11;
  let Inst{9-5}   = p;
  let Inst{4-0}   = len;
}
class DepD64CG<bit I, dag ins, string asm>
    : PARISCInst<(outs GPRC64:$t), ins, asm, []> {
  bits<5> t; bits<6> p; bits<6> len;
  let Inst{31-27} = 0b11110;
  let Inst{26}    = I;          // 0x3c depd, 0x3d depdi
  let Inst{25-21} = t;
  let Inst{15-13} = 0;
  let Inst{12}    = len{5};
  let Inst{11}    = p{5};
  let Inst{10}    = 1;
  let Inst{9-5}   = p{4-0};
  let Inst{4-0}   = len{4-0};
}
def DEPD64 : DepD64CG<0, (ins GPRC64:$src, GPRC64:$r, depdpos:$p, shlen6:$len),
                      "depd\t$r, $p, $len, $t"> {
  bits<5> r;
  let Inst{20-16} = r;
}
}

// Assembler-only system/privileged instructions.
def SYNC  : PARISCInst<(outs), (ins), "sync", []> { let Inst = 0x00000400; }
// Power management: disable and enable, both fixed encodings.  The kernel
// brackets its idle loop with them.
def PMDIS : PARISCInst<(outs), (ins), "pmdis", []> { let Inst = 0x30000280; }
def PMENB : PARISCInst<(outs), (ins), "pmenb", []> { let Inst = 0x30000680; }
def BREAK : PARISCInst<(outs), (ins i32imm:$i5, i32imm:$i13),
    "break\t$i5,$i13", []> {
  bits<5>  i5;
  bits<13> i13;
  let Inst{31-26} = 0b000000;
  let Inst{25-13} = i13;
  let Inst{12-5}  = 0b00000000;
  let Inst{4-0}   = i5;
}
def RFI   : PARISCInst<(outs), (ins), "rfi", []> {
  let Inst = 0x00000c00; let isTerminator = 1; let isBarrier = 1;
}
def RFI_R : PARISCInst<(outs), (ins), "rfi,r", []> {
  let Inst = 0x00000ca0; let isTerminator = 1; let isBarrier = 1;
}
// The system mask is ten bits wide on PA2.0, and the field is split: the low
// five sit where the narrow form's whole field was, the high five above them.
// The wide-mode bit, 0x200, is the one the kernel's boot code clears.
def RSM   : PARISCInst<(outs GPRC:$rd), (ins i32imm:$i), "rsm\t$i,$rd", []> {
  bits<5> rd;
  bits<10> i;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = i{9-5};
  let Inst{20-16} = i{4-0};
  let Inst{11-5}  = 0x73;
  let Inst{4-0}   = rd;
  let Inst{15-12} = 0;
}
def SSM   : PARISCInst<(outs GPRC:$rd), (ins i32imm:$i), "ssm\t$i,$rd", []> {
  bits<5> rd;
  bits<10> i;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = i{9-5};
  let Inst{20-16} = i{4-0};
  let Inst{11-5}  = 0x6b;
  let Inst{4-0}   = rd;
  let Inst{15-12} = 0;
}
def MTSM  : PARISCInst<(outs), (ins GPRC:$rs), "mtsm\t$rs", []> {
  bits<5> rs;
  let Inst{31-26} = 0b000000;
  let Inst{20-16} = rs;
  let Inst{12-5}  = 0xC3;
  let Inst{25-21} = 0; let Inst{15-13} = 0; let Inst{4-0} = 0;
}
// Assembler-only 3-register ALU ops (and-complement, logical add, unit-add-cm).
def ANDCM  : ALUrrNbare<"andcm",  0x00>;
def ADDL   : ALUrrNbare<"add,l",  0x28>;
def UADDCM : ALUrrNbare<"uaddcm", 0x26>;
// hshl x, sa, t: x[20:16]; hshr[,s|,u] b, sa, t: b[25:21], bit 10 signed.
// sa is four bits at [9:6].
class HalfShiftOp<bit right, bit signed, string n, RegisterClass RC = GPRC>
    : PARISCInst<(outs RC:$t), (ins RC:$r, i32imm:$sa),
                 n # "\t$r, $sa, $t", []> {
  bits<5> t; bits<5> r; bits<4> sa;
  let Inst{31-26} = 0b111110;
  let Inst{25-21} = !if(right, r, 0); let Inst{20-16} = !if(right, 0, r);
  let Inst{15} = 1; let Inst{14} = right; let Inst{13-11} = 0b001;
  let Inst{10} = signed; let Inst{9-6} = sa; let Inst{5} = 0;
  let Inst{4-0} = t;
}
let SchedRW = [WriteShift] in {
let isCodeGenOnly = 1 in {
def HSHL64   : HalfShiftOp<0, 0, "hshl", GPRC64>;
def HSHR_U64 : HalfShiftOp<1, 0, "hshr,u", GPRC64>;
}
}
// Space-register moves (assembler only).
def MTSP : PARISCInst<(outs), (ins GPRC:$rs, spacereg:$sr),
    "mtsp\t$rs, $sr", []> {
  bits<5> rs;
  bits<3> sr;
  let Inst{31-26} = 0b000000;
  let Inst{20-16} = rs;
  let Inst{15-13} = sr;
  let Inst{12-5}  = 0xC1;
  let Inst{25-21} = 0; let Inst{4-0} = 0;
}
def MFSP : PARISCInst<(outs GPRC:$rd), (ins spacereg:$sr),
    "mfsp\t$sr, $rd", []> {
  bits<5> rd;
  bits<3> sr;
  let Inst{31-26} = 0b000000;
  let Inst{15-13} = sr;
  // Bit 12 is what tells this apart from mfia, which is otherwise identical.
  let Inst{12}    = 0;
  let Inst{11-5}  = 0x25;
  let Inst{4-0}   = rd;
  let Inst{25-16} = 0;
}

// mtsar rs  -- move rs to SAR (CR11).  Used before variable-shift ops.
def MTSAR : PARISCInst<(outs), (ins GPRC:$rs), "mtsar\t$rs", []> {
  let hasSideEffects = 0;
  bits<5> rs;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = 11;         // %cr11 (SAR)
  let Inst{20-16} = rs;
  let Inst{12} = 1;
  let Inst{11} = 1;
  let Inst{6}  = 1;             // 0x1840
  let Defs = [SAR];
  // Bit 7 set is mtsarcm.
  let Inst{15-13} = 0; let Inst{10-7} = 0; let Inst{5-0} = 0;
}
// zvdep rs, 32, rd  -- zero-variable-deposit: rd = rs << SAR (logical left shift)
let isCodeGenOnly = 1 in def ZVDEP : PARISCInst<(outs GPRC:$rd), (ins GPRC:$rs),
    "zvdep\t$rs, 32, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs;
  let Inst{31-26} = 0b110101;   // 0x35
  let Inst{25-21} = rd;
  let Inst{20-16} = rs;
  let Uses = [SAR];
  // No condition, and a length of 32, stored as 32 - len.
  let Inst{15-0}  = 0;
}
// vshd r0, rs, rd  -- variable-shift-double: rd = {r0:rs} >> SAR (logical right shift)
let isCodeGenOnly = 1 in def VSHD : PARISCInst<(outs GPRC:$rd), (ins GPRC:$rs),
    "vshd\t%r0, $rs, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs;
  let Inst{31-26} = 0b110100;   // 0x34
  let Inst{25-21} = rs;
  let Inst{4-0}   = rd;
  let Uses = [SAR];
}
// vextrs rs, 32, rd  -- variable-extract-signed: rd = rs >> SAR (arithmetic right shift)
let isCodeGenOnly = 1 in def VEXTRS : PARISCInst<(outs GPRC:$rd), (ins GPRC:$rs),
    "vextrs\t$rs, 32, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs;
  let Inst{31-26} = 0b110100;   // 0x34
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{12}    = 1;
  let Inst{10}    = 1;
  let Uses = [SAR];
  // No condition, and a length of 32, stored as 32 - len.
  let Inst{15-13} = 0; let Inst{11} = 0; let Inst{9-0} = 0;
}
// Register-indexed loads for codegen: fixed forms of LOAD_INDEXED, which the
// assembler builds from the completers.  ,s scales the index by the access
// size.
let isCodeGenOnly = 1, mayLoad = 1, hasSideEffects = 0,
    SchedRW = [WriteLoad] in
class LoadIdx<bits<3> size, bit scale, string mnem, RegisterClass RC = GPRC>
    : PARISCInst<(outs RC:$t), (ins RC:$x, RC:$b),
                 mnem # "\t$x($b), $t", []> {
  bits<5> t; bits<5> x; bits<5> b;
  let Inst{31-26} = 0b000011; let Inst{25-21} = b; let Inst{20-16} = x;
  let Inst{15-14} = 0; let Inst{13} = scale; let Inst{12-9} = 0;
  let Inst{8-6} = size; let Inst{5} = 0; let Inst{4-0} = t;
}
def LDBX   : LoadIdx<0, 0, "ldbx">;
def LDHX   : LoadIdx<1, 0, "ldhx">;
def LDHX_S : LoadIdx<1, 1, "ldhx,s">;
def LDWX   : LoadIdx<2, 0, "ldwx">;
def LDWX_S : LoadIdx<2, 1, "ldwx,s">;
def LDBX64   : LoadIdx<0, 0, "ldbx", GPRC64>;
def LDHX64   : LoadIdx<1, 0, "ldhx", GPRC64>;
def LDHX64_S : LoadIdx<1, 1, "ldhx,s", GPRC64>;
def LDWX64   : LoadIdx<2, 0, "ldwx", GPRC64>;
def LDWX64_S : LoadIdx<2, 1, "ldwx,s", GPRC64>;
// No lddx: the doubleword form only has the PA 2.0 name.
def LDDX     : LoadIdx<3, 0, "ldd", GPRC64>;
def LDDX_S   : LoadIdx<3, 1, "ldd,s", GPRC64>;

// FP arithmetic (3-operand: src1, src2, dst)
// FP two-source arithmetic: opcode 0x0C, r1[25:21], r2[20:16], sub-op [15:13]
// (fadd=0 fsub=1 fmpy=2 fdiv=3), format [12:11] (sgl=0 dbl=1), class bits
// [10:9]=3, [8:5]=0, rd[4:0].  Every bit outside the operands is fixed, as in
// gas's opcode table, so that the decoder cannot mistake one class for
// another.
class FPARITH32<string op, SDNode node, bits<2> subop>
    : PARISCInst<(outs FPR32:$rd), (ins FPR32:$r1, FPR32:$r2),
                 op # "\t$r1, $r2, $rd",
                 [(set f32:$rd, (node f32:$r1, f32:$r2))]> {
  bits<5> rd;
  bits<5> r1;
  bits<5> r2;
  let Inst{31-26} = 0b001100;
  let Inst{25-21} = r1;
  let Inst{20-16} = r2;
  let Inst{15}    = 0;
  let Inst{14-13} = subop;
  let Inst{12-11} = 0b00;       // sgl
  let Inst{10-9}  = 0b11;
  let Inst{8-5}   = 0;
  let Inst{4-0}   = rd;
}
class FPARITH64<string op, SDNode node, bits<2> subop>
    : PARISCInst<(outs FPR64:$rd), (ins FPR64:$r1, FPR64:$r2),
                 op # "\t$r1, $r2, $rd",
                 [(set f64:$rd, (node f64:$r1, f64:$r2))]> {
  bits<5> rd;
  bits<5> r1;
  bits<5> r2;
  let Inst{31-26} = 0b001100;
  let Inst{25-21} = r1;
  let Inst{20-16} = r2;
  let Inst{15}    = 0;
  let Inst{14-13} = subop;
  let Inst{12-11} = 0b01;       // dbl
  let Inst{10-9}  = 0b11;
  let Inst{8-5}   = 0;
  let Inst{4-0}   = rd;
}
// FP one-source op: opcode 0x0C, r1[25:21], [20:16]=0, op3 [15:13] (fcpy=2
// fabs=3 fsqrt=4), format [12:11], class [10:9]=0, [8:5]=0, rd[4:0].
class FPUnary<RegisterClass RC, string op, list<dag> pat, bits<3> op3, bits<2> fmt>
    : PARISCInst<(outs RC:$rd), (ins RC:$r1), op # "\t$r1, $rd", pat> {
  bits<5> rd;
  bits<5> r1;
  let Inst{31-26} = 0b001100;
  let Inst{25-21} = r1;
  let Inst{20-16} = 0;
  let Inst{15-13} = op3;
  let Inst{12-11} = fmt;
  let Inst{10-5}  = 0;
  let Inst{4-0}   = rd;
}
// FP format conversion: opcode 0x0C, r1[25:21], [20:17]=0, an 8-bit sub-op in
// Inst[16:9] that selects the conversion (source/target format + class bits),
// [8:5]=0, rd[4:0].
class FPConv<RegisterClass RCd, RegisterClass RCs, string op, list<dag> pat,
             bits<8> sub>
    : PARISCInst<(outs RCd:$rd), (ins RCs:$r1), op # "\t$r1, $rd", pat> {
  bits<5> rd;
  bits<5> r1;
  let Inst{31-26} = 0b001100;
  let Inst{25-21} = r1;
  let Inst{20-17} = 0;
  let Inst{16-9}  = sub;
  let Inst{8-5}   = 0;
  let Inst{4-0}   = rd;
}
// FP compare: opcode 0x0C, r1[25:21], r2[20:16], [15:13]=0 (where PA 2.0 names
// one of several compare bits; only the first is used), format [12:11], class
// [10:9]=2, [8:5]=0, 5-bit condition [4:0].  Sets FPSR (tested by ftest).
let SchedRW = [WriteFPCmp] in
class FPCmp<RegisterClass RC, string fmt, string cond, bits<5> cv, bits<1> f>
    : PARISCInst<(outs), (ins RC:$r1, RC:$r2),
                 "fcmp," # fmt # "," # cond # "\t$r1, $r2", []> {
  bits<5> r1;
  bits<5> r2;
  let Inst{31-26} = 0b001100;
  let Inst{25-21} = r1;
  let Inst{20-16} = r2;
  let Inst{15-13} = 0;
  let Inst{12}    = 0;
  let Inst{11}    = f;
  let Inst{10-9}  = 0b10;
  let Inst{8-5}   = 0;
  let Inst{4-0}   = cv;
  let Defs = [FPSR];
}
// FP short-displacement load/store: opcode 9 (word) / 11 (double), base[25:21],
// 5-bit displacement [20:16], short-form bit12, store bit9, freg[4:0].
let SchedRW = [WriteFPALU] in {
def FADD_SGL : FPARITH32<"fadd,sgl", fadd, 0>;
def FADD_DBL : FPARITH64<"fadd,dbl", fadd, 0>;
def FSUB_SGL : FPARITH32<"fsub,sgl", fsub, 1>;
def FSUB_DBL : FPARITH64<"fsub,dbl", fsub, 1>;
}
let SchedRW = [WriteFPMulSgl] in
def FMPY_SGL : FPARITH32<"fmpy,sgl", fmul, 2>;
let SchedRW = [WriteFPMulDbl] in
def FMPY_DBL : FPARITH64<"fmpy,dbl", fmul, 2>;
let SchedRW = [WriteFPDivSgl] in
def FDIV_SGL : FPARITH32<"fdiv,sgl", fdiv, 3>;
let SchedRW = [WriteFPDivDbl] in
def FDIV_DBL : FPARITH64<"fdiv,dbl", fdiv, 3>;
// fmpyfadd/fmpynfadd rm1, rm2, ra, t: PA 2.0's fused multiply-add, opcode
// 0x2e, t = rm1 * rm2 + ra (negated product for fmpynfadd).  ra's field is
// split, its high three bits in 15-13 and its low two in 10-9.  Bit 11 is the
// format, and the single-precision form takes either half: bit 7 for rm1,
// 12 for rm2, 8 for ra and 6 for t.
class FMPYFADDOp<RegisterClass RC, string op, bit dbl, bit neg>
    : PARISCInst<(outs RC:$t), (ins RC:$rm1, RC:$rm2, RC:$ra),
                 op # "\t$rm1, $rm2, $ra, $t", []> {
  bits<6> t; bits<6> rm1; bits<6> rm2; bits<6> ra;
  let SchedRW = [!if(dbl, WriteFPMulDbl, WriteFPMulSgl)];
  let Inst{31-26} = 0b101110;
  let Inst{25-21} = rm1{4-0}; let Inst{20-16} = rm2{4-0};
  let Inst{15-13} = ra{4-2};  let Inst{12} = !if(dbl, 0, rm2{5});
  let Inst{11} = dbl;         let Inst{10-9} = ra{1-0};
  let Inst{8} = !if(dbl, 0, ra{5}); let Inst{7} = !if(dbl, 0, rm1{5});
  let Inst{6} = !if(dbl, 0, t{5});  let Inst{5} = neg;
  let Inst{4-0} = t{4-0};
}
// Code generation's twins on the allocatable left halves.
let isCodeGenOnly = 1 in {
def FMPYFADD_SGL_L  : FMPYFADDOp<FPR32, "fmpyfadd,sgl", 0, 0>;
def FMPYNFADD_SGL_L : FMPYFADDOp<FPR32, "fmpynfadd,sgl", 0, 1>;
}
// FP unary operations (2-operand: src, dst).  op3: fabs=3, fsqrt=4.
def FABS_SGL : FPUnary<FPR32, "fabs,sgl", [(set f32:$rd, (fabs f32:$r1))], 3, 0b00>;
def FABS_DBL : FPUnary<FPR64, "fabs,dbl", [(set f64:$rd, (fabs f64:$r1))], 3, 0b01>;
// Note: PA-RISC has no fneg instruction; FNEG is Expanded to FSUB(0.0, x).
def FSQRT_SGL : FPUnary<FPR32, "fsqrt,sgl", [(set f32:$rd, (fsqrt f32:$r1))], 4, 0b00>;
def FSQRT_DBL : FPUnary<FPR64, "fsqrt,dbl", [(set f64:$rd, (fsqrt f64:$r1))], 4, 0b01>;
// FP copy (register-to-register move)
let isAsCheapAsAMove = 1, hasSideEffects = 0 in {
def FCPY_SGL : FPUnary<FPR32, "fcpy,sgl", [], 2, 0b00>;
def FCPY_DBL : FPUnary<FPR64, "fcpy,dbl", [], 2, 0b01>;
}
// +0.0 is a copy of %fr0, which an operation reads as zero, as gcc makes it.
// With no operand it rematerializes; it is fcpy's encoding, so only codegen
// uses it.
def fpimm0 : FPImmLeaf<fAny, [{ return Imm.isPosZero(); }]>;
class FPZero<RegisterClass RC, string op, ValueType VT, bits<2> fmt>
    : PARISCInst<(outs RC:$rd), (ins), op # "\t%fr0, $rd",
                 [(set VT:$rd, fpimm0)]> {
  bits<5> rd;
  let SchedRW = [WriteFPALU];
  let Inst{31-26} = 0b001100;
  let Inst{25-21} = 0;
  let Inst{20-16} = 0;
  let Inst{15-13} = 2;
  let Inst{12-11} = fmt;
  let Inst{10-5}  = 0;
  let Inst{4-0}   = rd;
}
let isCodeGenOnly = 1, isAsCheapAsAMove = 1, isReMaterializable = 1,
    hasSideEffects = 0 in {
def FZERO_SGL : FPZero<FPR32, "fcpy,sgl", f32, 0b00>;
def FZERO_DBL : FPZero<FPR64, "fcpy,dbl", f64, 0b01>;
}
// FP format conversions: float32 <-> float64 (sub-op in Inst[16:9]).
def FCNVFF_SGL_DBL : FPConv<FPR64, FPR32, "fcnvff,sgl,dbl",
    [(set f64:$rd, (fpextend f32:$r1))], 0x11>;
def FCNVFF_DBL_SGL : FPConv<FPR32, FPR64, "fcnvff,dbl,sgl",
    [(set f32:$rd, (fpround f64:$r1))], 0x05>;
// FP conversion: integer (in FP reg left half) -> float/double.
def FCNVXF_SGL_SGL : FPConv<FPR32, FPR32, "fcnvxf,sgl,sgl", [], 0x41>;
def FCNVXF_SGL_DBL : FPConv<FPR64, FPR32, "fcnvxf,sgl,dbl", [], 0x51>;
// FP conversion: float/double -> integer (in FP reg left half), truncate.
def FCNVFXT_SGL_SGL : FPConv<FPR32, FPR32, "fcnvfxt,sgl,sgl", [], 0xC1>;
def FCNVFXT_DBL_SGL : FPConv<FPR32, FPR64, "fcnvfxt,dbl,sgl", [], 0xC5>;
// Wide-mode: doubleword integer (in a 64-bit FP reg) <-> float/double.
def FCNVXF_DBL_SGL  : FPConv<FPR32, FPR64, "fcnvxf,dbl,sgl",  [], 0x45>;
def FCNVXF_DBL_DBL  : FPConv<FPR64, FPR64, "fcnvxf,dbl,dbl",  [], 0x55>;
def FCNVFXT_SGL_DBL : FPConv<FPR64, FPR32, "fcnvfxt,sgl,dbl", [], 0xD1>;
def FCNVFXT_DBL_DBL : FPConv<FPR64, FPR64, "fcnvfxt,dbl,dbl", [], 0xD5>;
// FP compare: sets T-bit in FP status register (FPSR).
// Format: fcmp,{sgl|dbl},{cond} src1, src2
class FCMP32<string cond, bits<5> cv> : FPCmp<FPR32, "sgl", cond, cv, 0>;
class FCMP64<string cond, bits<5> cv> : FPCmp<FPR64, "dbl", cond, cv, 1>;
def FCMP_EQ_SGL  : FCMP32<"=",   4>;  def FCMP_EQ_DBL  : FCMP64<"=",   4>;
def FCMP_NE_SGL  : FCMP32<"<>", 25>;  def FCMP_NE_DBL  : FCMP64<"<>", 25>;
def FCMP_LT_SGL  : FCMP32<"<",   9>;  def FCMP_LT_DBL  : FCMP64<"<",   9>;
def FCMP_LE_SGL  : FCMP32<"<=", 13>;  def FCMP_LE_DBL  : FCMP64<"<=", 13>;
def FCMP_GT_SGL  : FCMP32<">",  17>;  def FCMP_GT_DBL  : FCMP64<">",  17>;
def FCMP_GE_SGL  : FCMP32<">=", 21>;  def FCMP_GE_DBL  : FCMP64<">=", 21>;
// Ordered / unordered
def FCMP_ORD_SGL : FCMP32<"!?", 28>;  def FCMP_ORD_DBL : FCMP64<"!?", 28>;
def FCMP_UNO_SGL : FCMP32<"?",   2>;  def FCMP_UNO_DBL : FCMP64<"?",   2>;
// Unordered-or-complement conditions (negated ordered comparisons)
def FCMP_NOT_GT_SGL : FCMP32<"!>",  15>; def FCMP_NOT_GT_DBL : FCMP64<"!>",  15>;
def FCMP_NOT_LT_SGL : FCMP32<"!<",  23>; def FCMP_NOT_LT_DBL : FCMP64<"!<",  23>;
def FCMP_NOT_GE_SGL : FCMP32<"!>=", 11>; def FCMP_NOT_GE_DBL : FCMP64<"!>=", 11>;
def FCMP_NOT_LE_SGL : FCMP32<"!<=", 19>; def FCMP_NOT_LE_DBL : FCMP64<"!<=", 19>;
// FTEST: reads T-bit from FPSR; if T-bit clear, nullifies the next instruction.
def FTEST : PARISCInst<(outs), (ins), "ftest", []> {
  let Inst = 0x30002420;
  let Uses = [FPSR];
  let hasSideEffects = 1;
}
// PARISC_FSETCC32/64: FP compare producing an i32 0/1 result.
// Expanded in PARISCAsmPrinter::emitInstruction to the branchless sequence:
//   ldo  0(%r0), DST
//   fcmp,cond  LHS, RHS
//   ftest
//   ldo  1(%r0), DST
// This avoids block-placement and instruction-scheduling interference with
// the ftest/branch idiom that block-structure expansion suffers from.
let isCodeGenOnly = 1 in def PARISC_FSETCC32 : PARISCInst<
    (outs GPRC:$dst),
    (ins FPR32:$lhs, FPR32:$rhs, i32imm:$cmp_opc),
    "", []> {
  let Inst = 0;
}
let isCodeGenOnly = 1 in def PARISC_FSETCC64 : PARISCInst<
    (outs GPRC:$dst),
    (ins FPR64:$lhs, FPR64:$rhs, i32imm:$cmp_opc),
    "", []> {
  let Inst = 0;
}
