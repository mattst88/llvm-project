//===-- PARISCInstrInfo.td - PARISC Instruction Definitions -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "PARISCInstrFormats.td"

//===----------------------------------------------------------------------===//
// Operand definitions
//===----------------------------------------------------------------------===//

def simm5 : Operand<i32>, ImmLeaf<i32, [{return isInt<5>(Imm);}]> {
  let OperandType = "OPERAND_SIMM5";
  let OperandNamespace = "PARISCOp";
}

def simm14 : Operand<i32>, ImmLeaf<i32, [{return isInt<14>(Imm);}]> {
  let OperandType = "OPERAND_SIMM14";
  let OperandNamespace = "PARISCOp";
  // 14-bit low-sign-unextended displacement; an expression relocates as
  // R_PARISC_DIR14R (or TPREL14R).
  let EncoderMethod = "getDisp14OpValue";
  let DecoderMethod = "decodeSimm14";
}

// The same displacement seen from wide mode, where the value it is added to is
// a 64-bit register, so the pattern has to match an i64 immediate.
def simm14_64 : Operand<i64>, ImmLeaf<i64, [{return isInt<14>(Imm);}]> {
  let OperandType = "OPERAND_SIMM14";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp14OpValue";
  let DecoderMethod = "decodeSimm14";
}

// The same field as seen by ldd and std.  A doubleword access spends the low
// three bits of the displacement field on something else, so it can only reach
// a multiple of eight -- GNU as says "field not properly aligned [8]" for the
// rest -- and folding an offset into one has to check.
def simm14_64_d : Operand<i64>,
                  ImmLeaf<i64, [{return isInt<14>(Imm) && (Imm % 8) == 0;}]> {
  let OperandType = "OPERAND_SIMM14_D8";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp14OpValue";
  let DecoderMethod = "decodeSimm14";
}
// The displacement of ldo and the long loads and stores.  Narrow mode keeps a
// space register in [15:14], above the 14-bit field (ldo leaves it clear);
// wide mode gives those two bits to the displacement, which then reaches +-32K
// (GNU as's assemble_16).  Code generation only folds what fits in 14 bits,
// which both modes encode alike.
def disp16 : Operand<i32>, ImmLeaf<i32, [{return isInt<14>(Imm);}]> {
  let OperandType = "OPERAND_DISP16";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp16OpValue";
  let DecoderMethod = "decodeDisp16";
}
def disp16_64_d : Operand<i64>,
                  ImmLeaf<i64, [{return isInt<14>(Imm) && (Imm % 8) == 0;}]> {
  let OperandType = "OPERAND_DISP16_D8";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp16OpValue";
  let DecoderMethod = "decodeDisp16";
}
// The same, for the base-modifying forms, whose base is a word in narrow mode.
def simm14_d : Operand<i32> {
  let OperandType = "OPERAND_SIMM14_D8";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp14OpValue";
  let DecoderMethod = "decodeSimm14";
}
// The word form, which spends the low two bits of the field.
def simm14_w : Operand<i32> {
  let OperandType = "OPERAND_SIMM14_D4";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp14OpValue";
  let DecoderMethod = "decodeSimm14";
}
// ldwm's and stwm's displacement, 16 bits in wide mode like the long loads'
// and stores.  "${off:M}" prints "m", or ",ma" or ",mb" for a displacement
// that only the ldw and stw spellings of them take.
def disp16_m : Operand<i32> {
  let OperandType = "OPERAND_DISP16";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp16OpValue";
  let DecoderMethod = "decodeDisp16";
  let PrintMethod = "printModifyDisp";
}
// The same, for PA 2.0's ldw and stw with base modify, whose completer the
// displacement's sign decides; "${off:m}" prints it.
def disp16_wm : Operand<i32> {
  let OperandType = "OPERAND_DISP16_D4";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp16OpValue";
  let DecoderMethod = "decodeDisp16";
  let PrintMethod = "printModifyDisp";
}
// The FP long forms', whose low bits the opcode fixes: bits 2-1 for fldw and
// fstw, bits 3-1 for fldd and fstd.  The decoders clear those first.
def disp16_w : Operand<i32> {
  let OperandType = "OPERAND_DISP16_D4";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp16OpValue";
  let DecoderMethod = "decodeDisp16W";
}
def disp16_d : Operand<i32> {
  let OperandType = "OPERAND_DISP16_D8";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp16OpValue";
  let DecoderMethod = "decodeDisp16D";
}
// The 14-bit one, for those that name a space register.
def simm14_wm : Operand<i32> {
  let OperandType = "OPERAND_SIMM14_D4";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDisp14OpValue";
  let DecoderMethod = "decodeSimm14";
  let PrintMethod = "printModifyDisp";
}

def simm21 : Operand<i32>, ImmLeaf<i32, [{return isInt<21>(Imm);}]> {
  let OperandType = "OPERAND_IMMEDIATE";
  // 21-bit assemble_21-scrambled immediate; an expression relocates as
  // R_PARISC_DIR21L (or TPREL21L / DLTIND21L).  Used by ldil/addil.
  let EncoderMethod = "getAssemble21OpValue";
  let DecoderMethod = "decodeAssemble21";
}

// 11-bit low-sign-unextended immediate at Inst[10:0] (addi / addi,cond /
// subi,cond / cmpiclr).  Immediate-only (no relocation form).
def imm11 : Operand<i32> {
  let OperandType = "OPERAND_SIMM11";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getImm11OpValue";
  let DecoderMethod = "decodeSimm11";
}

// 5-bit low-sign-unextended immediate at Inst[20:16] (movib source).
def imm5 : Operand<i32> {
  let OperandType = "OPERAND_SIMM5";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getImm5OpValue";
  let DecoderMethod = "decodeSimm5";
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

// Space selector that maps "no space" (-1) to sr0 (TLB / cache / lci).  The
// field is three bits on the instruction side and two on the data side (bit
// 12 set), where bit 13 belongs to the sub-opcode.
def spacesel0 : Operand<i32> {
  let OperandType = "OPERAND_CACHE_SP";
  let OperandNamespace = "PARISCOp";
  let PrintMethod = "printSpaceSel";
  let EncoderMethod = "getSpaceSelOrZeroOpValue";
  // The field holds the space number scrambled, the same way the three-bit
  // selector above does, so it comes back out the same way; zero is the form
  // written without one.
  let DecoderMethod = "decodeSpaceSelOrNone";
}

// 2-bit space selector (sr & 3) at Inst[15:14], for the loads and stores and
// the probe forms.
def spacesel2 : Operand<i32> {
  let OperandType = "OPERAND_SPACE2";
  let OperandNamespace = "PARISCOp";
  let PrintMethod = "printSpaceSel";
  let EncoderMethod = "getSpaceSel2OrZeroOpValue";
  let DecoderMethod = "decodeSpaceSel2OrNone";
}

// Word extract/deposit length field, encoded as (32 - len) at Inst[4:0].
def deplen : Operand<i32> {
  let OperandType = "OPERAND_LEN32";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDepLenOpValue";
  let DecoderMethod = "decodeDepLen";
}

// Deposit bit position, encoded as (31 - p) at Inst[9:5].
def deppos : Operand<i32> {
  let OperandType = "OPERAND_POS32";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDepPosOpValue";
  let DecoderMethod = "decodeDepPos";
}

// Deposit merge/zero-fill flag: Inst[10] holds NOT z (0 for the ,z zero-fill
// form, 1 for the plain merge form).
def depnotz : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let EncoderMethod = "getDepNotZeroOpValue";
  let DecoderMethod = "decodeDepNotZero";
  let PrintMethod = "printDepZ";
}

// Extract bit position, stored as written: the word forms take 0..31 and the
// doubleword forms 0..63.
def xpos : Operand<i32> {
  let OperandType = "OPERAND_POS32";
  let OperandNamespace = "PARISCOp";
}
def xdpos : Operand<i32> {
  let OperandType = "OPERAND_POS64";
  let OperandNamespace = "PARISCOp";
}

// 64-bit deposit/extract length: (64 - len) with bit 5 inverted (see the
// encoder); the .td scatters it to Inst[12] and Inst[4:0].
def dclen : Operand<i32> {
  let OperandType = "OPERAND_LEN64";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDep64LenOpValue";
  let DecoderMethod = "decodeDep64Len";
}

// 64-bit deposit position: 63 - p, scattered by the .td bit bindings.
def dcpos : Operand<i32> {
  let OperandType = "OPERAND_POS64";
  let OperandNamespace = "PARISCOp";
  let EncoderMethod = "getDep63PosOpValue";
  let DecoderMethod = "decodeDep63Pos";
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
// The doubleword forms' condition, which GNU as wants written ,*=.
def extractcond64 : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printExtractCond64";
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

// Base-modify completer, printed as ",m".
def modifyflag : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printModify";
}

// movb/movib condition completer.
def movbcond : Operand<i32> {
  let OperandType = "OPERAND_IMMEDIATE";
  let PrintMethod = "printMovbCond";
}

// PC-relative branch and call targets.  A symbol emits an R_PARISC_PCREL*F
// fixup that the AsmBackend or the linker fills.  A number is a byte
// displacement from the branch plus 8, as GNU as reads it; the encoder
// scatters it into the w fields, and the instruction records slice those at
// the positions the word holds them, so the operand's value is laid out like
// the instruction.
class PARISCBranchTarget<ValueType vt, int width> : Operand<vt> {
  let OperandType = "OPERAND_PCREL";
  let EncoderMethod = "getBranchTarget" # width # "OpValue";
  let DecoderMethod = "decodeBranchTarget" # width;
  let PrintMethod = "printBranchTarget";
}

def brtarget : PARISCBranchTarget<OtherVT, 17>;
def calltarget : PARISCBranchTarget<i32, 17>;
def calltarget22 : PARISCBranchTarget<i32, 22>;
// The 12-bit compare-and-branch target.
def brtarget12 : PARISCBranchTarget<OtherVT, 12>;

// Pattern leaf: value fits in a 5-bit signed immediate.
def immSExt5 : PatLeaf<(imm), [{
  return isInt<5>(N->getSExtValue());
}]>;

// Pattern leaf: value fits in a 14-bit signed immediate.
def immSExt14 : PatLeaf<(imm), [{
  return isInt<14>(N->getSExtValue());
}]>;

// A base plus a constant displacement that fits, split for a load or store:
// fourteen bits for the integer forms, a multiple of eight as well for ldd and
// std, and five bits for the short floating-point forms.  An or of bits the
// base has clear counts as an add.  The integer forms take a frame index base
// as well.  The floating-point ones do not: a stack slot is rarely within five
// bits of the stack pointer, and eliminateFrameIndex would then put an ldo to
// %r1 before every access, where one register holding the address serves them
// all.  The exception is a narrow transfer slot, which is likely to end up at
// -16(%sp).  GlobalISel has no equivalent; it folds the displacement after
// selection instead.
def addr14     : ComplexPattern<i32, 2, "selectAddrImm<14, 1>",
                                [add, or, frameindex]>;
def addr5      : ComplexPattern<i32, 2, "selectAddrImm<5, 1, false>",
                                [add, or, frameindex]>;
def addr14_64  : ComplexPattern<i64, 2, "selectAddrImm<14, 1>",
                                [add, or, frameindex]>;
def addr14d_64 : ComplexPattern<i64, 2, "selectAddrImm<14, 8>",
                                [add, or, frameindex]>;
def addr5_64   : ComplexPattern<i64, 2, "selectAddrImm<5, 1, false>",
                                [add, or]>;
// Wide, the long floating-point forms reach fourteen bits, which a stack slot
// is within, as gcc uses them.
def addrfpw_64 : ComplexPattern<i64, 2, "selectAddrFPLong<4>",
                                [add, or, frameindex]>;
def addrfpd_64 : ComplexPattern<i64, 2, "selectAddrFPLong<8>",
                                [add, or, frameindex]>;
// So they do in narrow mode on PA 2.0, sparing the ldo gcc spends there.
def addrfpw : ComplexPattern<i32, 2, "selectAddrFPLong<4>",
                             [add, or, frameindex]>;
def addrfpd : ComplexPattern<i32, 2, "selectAddrFPLong<8>",
                             [add, or, frameindex]>;

// An address that is the sum of two registers, for the indexed loads: a base
// plus an index shifted left by Shift, which the ,s forms scale by the access
// size, or with Shift 0 any two registers.  A constant addend is left to the
// displacement forms.
def addrx0 : ComplexPattern<i32, 2, "selectAddrIndexed<0>", [add]>;
def addrx1 : ComplexPattern<i32, 2, "selectAddrIndexed<1>", [add]>;
def addrx2 : ComplexPattern<i32, 2, "selectAddrIndexed<2>", [add]>;
def addrx3 : ComplexPattern<i32, 2, "selectAddrIndexed<3>", [add]>;
def addrx0_64 : ComplexPattern<i64, 2, "selectAddrIndexed<0>", [add]>;
def addrx1_64 : ComplexPattern<i64, 2, "selectAddrIndexed<1>", [add]>;
def addrx2_64 : ComplexPattern<i64, 2, "selectAddrIndexed<2>", [add]>;
def addrx3_64 : ComplexPattern<i64, 2, "selectAddrIndexed<3>", [add]>;

//===----------------------------------------------------------------------===//
// SDNode definitions
//===----------------------------------------------------------------------===//

// PARISCISD::RET_GLUE
def SDT_PARISCRet : SDTypeProfile<0, -1, []>;
def retglue : SDNode<"PARISCISD::RET_GLUE", SDT_PARISCRet,
    [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;

// PARISCISD::CALL
def SDT_PARISCCall : SDTypeProfile<0, -1, [SDTCisPtrTy<0>]>;
def PARISCcall : SDNode<"PARISCISD::CALL", SDT_PARISCCall,
    [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue, SDNPVariadic]>;

// PARISCISD::HI / PARISCISD::LO for global address materialisation.
def PARISCHi : SDNode<"PARISCISD::HI", SDTIntUnaryOp>;
def PARISCLo : SDNode<"PARISCISD::LO", SDTIntBinOp>;

// PARISCISD::TAIL_CALL
def SDT_PARISCTailCall : SDTypeProfile<0, -1, [SDTCisPtrTy<0>]>;
def PARISCtailcall : SDNode<"PARISCISD::TAIL_CALL", SDT_PARISCTailCall,
    [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;

// PARISCISD::TLSTP -- read thread pointer from %cr27.
def SDT_PARISC_TLSTP : SDTypeProfile<1, 0, [SDTCisVT<0, i32>]>;
def PARISCtlstp : SDNode<"PARISCISD::TLSTP", SDT_PARISC_TLSTP, []>;

// xmpyu: two f32 operands (each an integer in the FP register's low half) ->
// f64 holding the 64-bit unsigned product.
def SDT_PARISCxmpyu : SDTypeProfile<1, 2,
    [SDTCisVT<0, f64>, SDTCisVT<1, f32>, SDTCisVT<2, f32>]>;
def PARISCxmpyu : SDNode<"PARISCISD::XMPYU", SDT_PARISCxmpyu>;
def PARISCword_to_fp : SDNode<"PARISCISD::WORD_TO_FP",
    SDTypeProfile<1, 1, [SDTCisVT<0, f32>, SDTCisVT<1, i32>]>>;

// __builtin_setjmp / __builtin_longjmp.  Expanded post-ISel by a custom
// inserter; the buffer operand is a pointer (i32, or i64 in wide mode) into
// the jmpbuf.
def SDT_PARISCSetjmp  : SDTypeProfile<1, 1, [SDTCisVT<0, i32>, SDTCisPtrTy<1>]>;
def SDT_PARISCLongjmp : SDTypeProfile<0, 1, [SDTCisPtrTy<0>]>;
def parisc_setjmp  : SDNode<"PARISCISD::EH_SJLJ_SETJMP",  SDT_PARISCSetjmp,
                            [SDNPHasChain, SDNPSideEffect]>;
def parisc_longjmp : SDNode<"PARISCISD::EH_SJLJ_LONGJMP", SDT_PARISCLongjmp,
                            [SDNPHasChain, SDNPSideEffect]>;

// PARISCISD::PLABEL_ADDR -- load function plabel from GOT-indexed .data.rel.ro.local slot.
def PARISCplabel : SDNode<"PARISCISD::PLABEL_ADDR", SDTIntUnaryOp>;

// PARISCISD::DYNALLOC_ADDR -- a dynamic allocation's address from the old SP.
def PARISCdynallocaddr : SDNode<"PARISCISD::DYNALLOC_ADDR", SDTIntUnaryOp>;

// PARISCISD::GOT_ADDR -- load data-symbol address from GOT via DLTIND relocations.
def PARISCgotaddr : SDNode<"PARISCISD::GOT_ADDR", SDTIntUnaryOp>;

// PARISCISD::TLS_IE -- load a TP-relative TLS offset from the GOT via the
// LTOFF_TP relocations (Initial-Exec model).
def PARISCtlsie : SDNode<"PARISCISD::TLS_IE", SDTIntUnaryOp>;

// PARISCISD::TLS_GD_DESC / TLS_LDM_DESC -- materialize the __tls_get_addr
// descriptor address via the TLS_GD / TLS_LDM relocations.
def PARISCtlsgd  : SDNode<"PARISCISD::TLS_GD_DESC",  SDTIntUnaryOp>;
def PARISCtlsldm : SDNode<"PARISCISD::TLS_LDM_DESC", SDTIntUnaryOp>;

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

//===----------------------------------------------------------------------===//
// Pseudo: conditional select
// Lowers PARISCISD::SELECT_CC to a triangle BB structure.
// Operands: lhs, rhs, trueV, falseV, comb_opcode_imm
// The usesCustomInserter flag causes EmitInstrWithCustomInserter to run.
//===----------------------------------------------------------------------===//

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

// a CC b ? y : x, or a CC b ? $k : x, nullifying the copy or the ldi.
def CLR_MOV#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, RC:$a, RC:$b, RC:$y, i32imm:$cond), "", []>;
def ICLR_MOV#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, i32imm:$a, RC:$b, RC:$y, i32imm:$cond), "", []>;
def CLR_LDI#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, RC:$a, RC:$b, i32imm:$k, i32imm:$cond), "", []>;
def ICLR_LDI#D : PARISCInst<(outs RC:$dst),
    (ins RC:$x, i32imm:$a, RC:$b, i32imm:$k, i32imm:$cond), "", []>;
}
}

let isCodeGenOnly = 1, isPseudo = 1, Size = 8, hasSideEffects = 0,
    mayLoad = 0, mayStore = 0 in {
defm PARISC_ : CompareClearPseudos<GPRC, "">;
defm PARISC_ : CompareClearPseudos<GPRC64, "_D">;
}

// Expanded by PARISCExpandWordToFP once it has been hoisted and merged.
let isCodeGenOnly = 1, isPseudo = 1, Size = 8, hasSideEffects = 0,
    mayLoad = 0, mayStore = 0 in
def PARISC_WORD_TO_FP : PARISCInst<(outs FPR32:$dst), (ins GPRC:$src), "",
    [(set FPR32:$dst, (PARISCword_to_fp GPRC:$src))]>;

let isCodeGenOnly = 1 in def PARISC_SELECT : PARISCInst<
    (outs GPRC:$dst),
    (ins GPRC:$lhs, GPRC:$rhs, GPRC:$trueV, GPRC:$falseV, i32imm:$comb_opc),
    "", []> {
  let usesCustomInserter = 1;
  let Inst = 0;
}

// The same integer-compare select, but choosing between two FP values, as in
// `c ? x : y` where c is an int and x/y are float/double.  The compared values
// stay in GPRs and the selected ones in FP registers: there is no instruction
// that moves between the two files, so the selected values must never be given
// a GPRC class.
let isCodeGenOnly = 1 in def PARISC_SELECT_F32 : PARISCInst<
    (outs FPR32:$dst),
    (ins GPRC:$lhs, GPRC:$rhs, FPR32:$trueV, FPR32:$falseV, i32imm:$comb_opc),
    "", []> {
  let usesCustomInserter = 1;
  let Inst = 0;
}

let isCodeGenOnly = 1 in def PARISC_SELECT_F64 : PARISCInst<
    (outs FPR64:$dst),
    (ins GPRC:$lhs, GPRC:$rhs, FPR64:$trueV, FPR64:$falseV, i32imm:$comb_opc),
    "", []> {
  let usesCustomInserter = 1;
  let Inst = 0;
}

// Wide-mode i64 conditional select: the compared values and the selected values
// are all 64-bit, so lhs/rhs/trueV/falseV/dst are GPRC64 and comb_opc is a
// cmpb,* (CMPB_D_*) opcode.  Used for i64 SELECT_CC and SETCC.
let isCodeGenOnly = 1 in def PARISC_SELECT_D : PARISCInst<
    (outs GPRC64:$dst),
    (ins GPRC64:$lhs, GPRC64:$rhs, GPRC64:$trueV, GPRC64:$falseV,
         i32imm:$comb_opc),
    "", []> {
  let usesCustomInserter = 1;
  let Inst = 0;
}

// Wide-mode select between doubleword values on a comparison of the low words
// of two registers, with a comb (COMB_*) opcode: GlobalISel's i32 comparison,
// which would otherwise extend both operands to compare them with cmpb,*.
let isCodeGenOnly = 1 in def PARISC_SELECT_DW : PARISCInst<
    (outs GPRC64:$dst),
    (ins GPRC:$lhs, GPRC:$rhs, GPRC64:$trueV, GPRC64:$falseV,
         i32imm:$comb_opc),
    "", []> {
  let usesCustomInserter = 1;
  let Inst = 0;
}

//===----------------------------------------------------------------------===//
// Pseudos: __builtin_setjmp / __builtin_longjmp (llvm.eh.sjlj.*).
// Expanded to a multi-block structure by EmitInstrWithCustomInserter.
//===----------------------------------------------------------------------===//

let isCodeGenOnly = 1, usesCustomInserter = 1 in
def EH_SJLJ_SETJMP : PARISCInst<(outs GPRC:$dst), (ins GPRC:$buf), "",
    [(set GPRC:$dst, (parisc_setjmp GPRC:$buf))]> {
  let Inst = 0;
}

let isCodeGenOnly = 1, usesCustomInserter = 1,
    isTerminator = 1, isBarrier = 1, isBranch = 1, isIndirectBranch = 1 in
def EH_SJLJ_LONGJMP : PARISCInst<(outs), (ins GPRC:$buf), "",
    [(parisc_longjmp GPRC:$buf)]> {
  let Inst = 0;
}

// The wide forms: the buffer is a 64-bit pointer to doubleword slots.
let isCodeGenOnly = 1, usesCustomInserter = 1 in
def EH_SJLJ_SETJMP64 : PARISCInst<(outs GPRC:$dst), (ins GPRC64:$buf), "",
    [(set GPRC:$dst, (parisc_setjmp GPRC64:$buf))]> {
  let Inst = 0;
}

let isCodeGenOnly = 1, usesCustomInserter = 1,
    isTerminator = 1, isBarrier = 1, isBranch = 1, isIndirectBranch = 1 in
def EH_SJLJ_LONGJMP64 : PARISCInst<(outs), (ins GPRC64:$buf), "",
    [(parisc_longjmp GPRC64:$buf)]> {
  let Inst = 0;
}

// Emitted by the setjmp inserter at the end of the block holding the setjmp.
// It encodes nothing, but it is a branch to the block a returning longjmp
// resumes at: that edge is real and leaves the block with two successors, and
// a block with two successors and no terminator is a shape the rest of CodeGen
// does not expect -- MachineCSE's partial redundancy elimination, for one,
// hoists to getFirstTerminator() and would insert *after* the setup, on the
// far side of the clobber below.  X86, PowerPC and SystemZ all model their
// EH_SjLj_Setup the same way.  The all-clobber regmask the inserter attaches
// keeps any value from staying in a register across the setjmp.
let isCodeGenOnly = 1, hasSideEffects = 1, hasNoSchedulingInfo = 1,
    isBranch = 1, isTerminator = 1 in
def EH_SJLJ_SETUP : PARISCInst<(outs), (ins brtarget:$dst), "", []> {
  let Inst = 0;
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
// Pseudo: build a 64-bit GR64 register pair from two GPRs (inline asm only).
// Expanded to REG_SEQUENCE by EmitInstrWithCustomInserter after scheduling so
// the scheduler has a concrete register class for the Untyped def.
//===----------------------------------------------------------------------===//
let isCodeGenOnly = 1 in def PAIR64 : PARISCInst<(outs GR64:$dst), (ins GPRC:$hi, GPRC:$lo), "", []> {
  let usesCustomInserter = 1;
  let hasNoSchedulingInfo = 1;
  let Inst = 0;
}

// The address of a dynamic stack allocation: $sp less the outgoing-call area.
// Expanded to an ldo (addil+ldo for a large area) once the call frames are
// known, by PARISCFrameLowering::processFunctionBeforeFrameFinalized.
def DYNALLOC_ADDR : Pseudo<(outs GPRC:$rd), (ins GPRC:$sp), "",
    [(set GPRC:$rd, (PARISCdynallocaddr GPRC:$sp))]>;
def DYNALLOC_ADDR64 : Pseudo<(outs GPRC64:$rd), (ins GPRC64:$sp), "",
    [(set GPRC64:$rd, (PARISCdynallocaddr GPRC64:$sp))]>;

//===----------------------------------------------------------------------===//
// Pseudo: load function plabel from GOT-indexed .data.rel.ro.local slot.
// Expanded in PARISCAsmPrinter::emitInstruction to:
//   addil LT'.LPL_N, %r19   ; R_PARISC_DLTIND21L -- GOT-relative
//   ldw   RT'.LPL_N(%r1), rd ; R_PARISC_DLTIND14R
// where .LPL_N: .word P%function  in .data.rel.ro.local (R_PARISC_PLABEL32).
//===----------------------------------------------------------------------===//

// The addil the AsmPrinter expands these to reads the linkage-table register --
// %r19 in narrow mode, %dp in wide -- but nothing in the pseudo's operands says
// so.  Declare it: a call to another DSO or another module changes %dp, and the
// restore afterwards is a copy into %dp that the scheduler will happily sink
// past a GOT access that does not admit to reading it.
let Uses = [R19] in
def LOAD_FUNC_PLABEL : Pseudo<(outs GPRC:$rd), (ins i32imm:$sym), "",
    [(set GPRC:$rd, (PARISCplabel tglobaladdr:$sym))]>;

// Wide-mode variant: the descriptor slot is a 64-bit R_PARISC_FPTR64 value,
// loaded with ldd.  Selected in PARISCISelDAGToDAG (the i64 PLABEL_ADDR typing
// does not express as a pattern) and expanded in the AsmPrinter.  With no
// pattern to infer from, it would count as having side effects; like the
// narrow form, it reads only the linkage table, which does not change.
let Uses = [R27], hasSideEffects = 0 in
def LOAD_FUNC_PLABEL64 : Pseudo<(outs GPRC64:$rd), (ins i32imm:$sym), "", []>;

//===----------------------------------------------------------------------===//
// Pseudo: load data-symbol address from GOT.
// Expanded in PARISCAsmPrinter::emitInstruction to:
//   addil LT%sym, %r19   ; R_PARISC_DLTIND21L -- GOT-relative high
//   ldw   RT%sym(%r1), rd ; R_PARISC_DLTIND14R -- GOT-relative low
// rd = runtime address of sym (from GOT entry filled by the dynamic linker).
//===----------------------------------------------------------------------===//

let Uses = [R19] in
def LOAD_DATA_GOT : Pseudo<(outs GPRC:$rd), (ins i32imm:$sym), "",
    [(set GPRC:$rd, (PARISCgotaddr tglobaladdr:$sym))]>;

// Wide-mode variant: the GOT slot is 64-bit, so the AsmPrinter emits ldd.
// Selected in PARISCISelDAGToDAG (the i64/tglobaladdr typing does not express
// cleanly as a pattern).  Free of side effects, as LOAD_FUNC_PLABEL64 is.
let Uses = [R27], hasSideEffects = 0 in
def LOAD_DATA_GOT64 : Pseudo<(outs GPRC64:$rd), (ins i32imm:$sym), "", []>;

// TLS Initial-Exec: load the TP-relative offset from the GOT.  Expanded in the
// AsmPrinter to addil LT'sym(%r19) + ldw RT'sym(%r1) with the LTOFF_TP relocs.
let Uses = [R19] in
def LOAD_TLS_IE : Pseudo<(outs GPRC:$rd), (ins i32imm:$sym), "",
    [(set GPRC:$rd, (PARISCtlsie tglobaltlsaddr:$sym))]>;

// TLS General/Local-Dynamic descriptor: addil LT'sym(%r19) + ldo RT'sym(%r1),
// expanded in the AsmPrinter with the TLS_GD / TLS_LDM relocations.  The result
// is passed to __tls_get_addr.
let Uses = [R19] in {
def LOAD_TLS_GD : Pseudo<(outs GPRC:$rd), (ins i32imm:$sym), "",
    [(set GPRC:$rd, (PARISCtlsgd tglobaltlsaddr:$sym))]>;
def LOAD_TLS_LDM : Pseudo<(outs GPRC:$rd), (ins i32imm:$sym), "",
    [(set GPRC:$rd, (PARISCtlsldm tglobaltlsaddr:$sym))]>;
}

//===----------------------------------------------------------------------===//
// NOP
//===----------------------------------------------------------------------===//

// or %r0,%r0,%r0 -- canonical NOP encoding
def NOP : PARISCInst<(outs), (ins), "nop", []> {
  let Inst = 0x08000240;
  let hasSideEffects = 0;
}

//===----------------------------------------------------------------------===//
// Register copy
//===----------------------------------------------------------------------===//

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

//===----------------------------------------------------------------------===//
// Return
//===----------------------------------------------------------------------===//

// Narrow mode returns with bv,n %r0(%r2); wide mode (hppa64) with bve,n (%r2).
def IsWide  : Predicate<"Subtarget->isWide()">;
def NotWide : Predicate<"!Subtarget->isWide()">;
def HasPA20Insns : Predicate<"Subtarget->hasPA20Insns()">;
def UseSoftFloat : Predicate<"Subtarget->useSoftFloat()">;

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

//===----------------------------------------------------------------------===//
// Unconditional branch
//===----------------------------------------------------------------------===//

// Unconditional branch, opcode 0x3a, link %r0.  The 17-bit displacement is a
// PCREL17F fixup emitted by getBranchTarget17OpValue; $dst is bound so that
// encoder runs (it contributes 0 -- the AsmBackend ORs in the real bits).
let SchedRW = [WriteBranch] in
class BranchForm<bit nullify, list<dag> pattern>
    : PARISCInst<(outs), (ins brtarget:$dst), "b\t$dst", pattern> {
  bits<21> dst;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = 0;          // link = %r0
  let Inst{20-16} = dst{20-16};
  let Inst{12-2}  = dst{12-2};
  let Inst{0}     = dst{0};
  let Inst{15-13} = 0;          // the sub-opcode that tells b from bv and bve
  let Inst{1}     = nullify;
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
}

// Printed as b,n in the slot of a comb,n; the AsmPrinter gives any other a
// nop in its slot.
def BRANCH : BranchForm<1, [(br bb:$dst)]> { let AsmString = "b,n\t$dst"; }

// Plain `b $dst` -- unconditional branch, execute the delay slot (no nullify).
def BRANCH_NN : BranchForm<0, []>;

//===----------------------------------------------------------------------===//
// Conditional branches (compare-and-branch)
// PA-RISC comb,cond r1, r2, target -- branch if r1 cond r2
//===----------------------------------------------------------------------===//

// comb,cond r1, r2, dst -- opcode 0x20 (true) / 0x22 (false-sense), r2[25:21],
// r1[20:16], 3-bit condition [15:13], PCREL12F target.  $dst is bound to the
// displacement bits so getBranchTarget12OpValue runs (it contributes 0; the
// AsmBackend ORs in the real 12-bit displacement).
let SchedRW = [WriteBranch] in
class COMBbase<string mn, bit nul, string cond, bits<6> op, bits<3> condf,
               string sfx = "">
    : PARISCInst<(outs), (ins GPRC:$r1, GPRC:$r2, brtarget12:$dst),
                 mn # cond # sfx # "\t$r1, $r2, $dst", []> {
  bits<5>  r1;
  bits<5>  r2;
  bits<13> dst;
  let Inst{31-26} = op;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = condf;
  let Inst{12-2}  = dst{12-2};
  let Inst{0}  = dst{0};
  let Inst{1}     = nul;
  let isBranch = 1;
  let isTerminator = 1;
}

class COMB<string cond, bits<6> op, bits<3> condf>
    : COMBbase<!if(!empty(cond), "comb", "comb,"), 0, cond, op, condf>;

// Nullified variant (comb,cond,n): the delay-slot filler produces these when it
// moves the fall-through block's first instruction into the slot -- on a taken
// (forward) branch the nullify bit skips that instruction.  Never created by
// ISel, so no patterns.
//
// The nullify completer must come after the condition: GNU as accepts
// "comb,=,n" and rejects "comb,n,=" with "Invalid operands".
// Not code-generation only, unlike most of the hand-built forms: the delay
// slot filler emits these, so the disassembler has to be able to read them
// back.  The parser builds compare-branches from the completers it collects
// while reading the mnemonic rather than by matching these records.
class COMBN<string cond, bits<6> op, bits<3> condf>
    : COMBbase<!if(!empty(cond), "comb", "comb,"), 1, cond, op, condf, ",n">;

def COMB_EQ  : COMB<"=",   0b100000, 1>;   // 0x20
def COMB_NE  : COMB<"<>",  0b100010, 1>;   // 0x22
def COMB_LT  : COMB<"<",   0b100000, 2>;
def COMB_LE  : COMB<"<=",  0b100000, 3>;
def COMB_ULT : COMB<"<<",  0b100000, 4>;
def COMB_ULE : COMB<"<<=", 0b100000, 5>;
// Inverse conditions, needed by reverseBranchCondition for branch relaxation:
// the "false" opcode 0x22 with the field of the negated condition.
def COMB_GE  : COMB<">=",  0b100010, 2>;
def COMB_GT  : COMB<">",   0b100010, 3>;
def COMB_UGE : COMB<">>=", 0b100010, 4>;
def COMB_UGT : COMB<">>",  0b100010, 5>;

// Nullified variants (delay-slot filler only); same encoding with bit1 set.
def COMB_N_EQ  : COMBN<"=",   0b100000, 1>;
def COMB_N_NE  : COMBN<"<>",  0b100010, 1>;
def COMB_N_LT  : COMBN<"<",   0b100000, 2>;
def COMB_N_LE  : COMBN<"<=",  0b100000, 3>;
def COMB_N_ULT : COMBN<"<<",  0b100000, 4>;
def COMB_N_ULE : COMBN<"<<=", 0b100000, 5>;
def COMB_N_GE  : COMBN<">=",  0b100010, 2>;
def COMB_N_GT  : COMBN<">",   0b100010, 3>;
def COMB_N_UGE : COMBN<">>=", 0b100010, 4>;
def COMB_N_UGT : COMBN<">>",  0b100010, 5>;

// The rest of the condition field, which code generation never asks for: the
// never and always conditions and the overflow and parity tests.
def COMB_NEVER : COMB<"",    0b100000, 0>;
def COMB_SV    : COMB<"sv",  0b100000, 6>;
def COMB_OD    : COMB<"od",  0b100000, 7>;
def COMB_TR    : COMB<"tr",  0b100010, 0>;
def COMB_NSV   : COMB<"nsv", 0b100010, 6>;
def COMB_EV    : COMB<"ev",  0b100010, 7>;
def COMB_N_NEVER : COMBN<"",    0b100000, 0>;
def COMB_N_SV    : COMBN<"sv",  0b100000, 6>;
def COMB_N_OD    : COMBN<"od",  0b100000, 7>;
def COMB_N_TR    : COMBN<"tr",  0b100010, 0>;
def COMB_N_NSV   : COMBN<"nsv", 0b100010, 6>;
def COMB_N_EV    : COMBN<"ev",  0b100010, 7>;

//===----------------------------------------------------------------------===//
// Wide-mode 64-bit compare-and-branch: cmpb,*<cond> (the `*` completer selects
// a doubleword compare).  Same condition-field encoding as comb, but distinct
// opcodes: 0x27 for the true family (=, <, <=, <<, <<=) and 0x2f for the
// negated family (<>, >=, >, >>=, >>).  Selected for i64 BR_CC.
//===----------------------------------------------------------------------===//
let SchedRW = [WriteBranch] in
class CMPBbase<string cond, bits<6> op, bits<3> condf, bit nul = 0,
               string sfx = "">
    : PARISCInst<(outs), (ins GPRC64:$r1, GPRC64:$r2, brtarget12:$dst),
                 "cmpb,*" # cond # sfx # "\t$r1, $r2, $dst", []> {
  bits<5>  r1;
  bits<5>  r2;
  bits<13> dst;
  let Inst{31-26} = op;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = condf;
  let Inst{12-2}  = dst{12-2};
  let Inst{0}  = dst{0};
  let Inst{1}     = nul;
  let isBranch = 1;
  let isTerminator = 1;
}

// The nullified spelling, cmpb,*<cond>,n, which the kernel's cache flushing
// loops use.  As with comb, the completer comes after the condition.
class CMPBN<string cond, bits<6> op, bits<3> condf>
    : CMPBbase<cond, op, condf, 1, ",n">;

def CMPB_D_EQ  : CMPBbase<"=",   0b100111, 1>;   // 0x27
def CMPB_D_NE  : CMPBbase<"<>",  0b101111, 1>;   // 0x2f
def CMPB_D_LT  : CMPBbase<"<",   0b100111, 2>;
def CMPB_D_LE  : CMPBbase<"<=",  0b100111, 3>;
def CMPB_D_ULT : CMPBbase<"<<",  0b100111, 4>;
def CMPB_D_ULE : CMPBbase<"<<=", 0b100111, 5>;
def CMPB_D_GE  : CMPBbase<">=",  0b101111, 2>;
def CMPB_D_GT  : CMPBbase<">",   0b101111, 3>;
def CMPB_D_UGE : CMPBbase<">>=", 0b101111, 4>;
def CMPB_D_UGT : CMPBbase<">>",  0b101111, 5>;

def CMPB_D_EQ_N  : CMPBN<"=",   0b100111, 1>;
def CMPB_D_NE_N  : CMPBN<"<>",  0b101111, 1>;
def CMPB_D_LT_N  : CMPBN<"<",   0b100111, 2>;
def CMPB_D_LE_N  : CMPBN<"<=",  0b100111, 3>;
def CMPB_D_ULT_N : CMPBN<"<<",  0b100111, 4>;
def CMPB_D_ULE_N : CMPBN<"<<=", 0b100111, 5>;
def CMPB_D_GE_N  : CMPBN<">=",  0b101111, 2>;
def CMPB_D_GT_N  : CMPBN<">",   0b101111, 3>;
def CMPB_D_UGE_N : CMPBN<">>=", 0b101111, 4>;
def CMPB_D_UGT_N : CMPBN<">>",  0b101111, 5>;

// The rest of the condition field, as for comb: never, always, and the
// overflow and parity tests, which PA 2.0 kept for the doubleword compare.
def CMPB_D_NEVER : CMPBbase<"",    0b100111, 0>;
def CMPB_D_SV    : CMPBbase<"sv",  0b100111, 6>;
def CMPB_D_OD    : CMPBbase<"od",  0b100111, 7>;
def CMPB_D_TR    : CMPBbase<"tr",  0b101111, 0>;
def CMPB_D_NSV   : CMPBbase<"nsv", 0b101111, 6>;
def CMPB_D_EV    : CMPBbase<"ev",  0b101111, 7>;
def CMPB_D_NEVER_N : CMPBN<"",    0b100111, 0>;
def CMPB_D_SV_N    : CMPBN<"sv",  0b100111, 6>;
def CMPB_D_OD_N    : CMPBN<"od",  0b100111, 7>;
def CMPB_D_TR_N    : CMPBN<"tr",  0b101111, 0>;
def CMPB_D_NSV_N   : CMPBN<"nsv", 0b101111, 6>;
def CMPB_D_EV_N    : CMPBN<"ev",  0b101111, 7>;

//===----------------------------------------------------------------------===//
// Indirect branch via register: bv,n %r0(%target)
//===----------------------------------------------------------------------===//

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

// bv x(b) -- the target is b plus x shifted left three.  Code generation
// branches through BV and BV0, whose index is %r0; these carry the rest.
class BVXbase<bit nul, string sfx>
    : PARISCInst<(outs), (ins GPRC:$index, GPRC:$target),
                 "bv" # sfx # "\t$index($target)", []> {
  bits<5> index;
  bits<5> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target;
  let Inst{20-16} = index;
  let Inst{15-12} = 0b1100;     // ext[15:13]=110 (bv), bit 12 clear
  let Inst{11-2} = 0;
  let Inst{1} = nul;
  let Inst{0} = 0;
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
}
let SchedRW = [WriteBranch] in {
def BVX   : BVXbase<0, "">;
def BVX_N : BVXbase<1, ",n">;
}

//===----------------------------------------------------------------------===//
// Function call
//===----------------------------------------------------------------------===//

def BL : PARISCInst<(outs), (ins calltarget:$target),
    "bl\t$target, %r2", []> {
  bits<21> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = 2;          // link = %r2
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let Inst{15-13} = 0;          // the sub-opcode that tells bl from bv and bve
  let Inst{1}     = 0;
  let isCall = 1;
  let hasDelaySlot = 1;
  let Defs = [R2, R31];
}

// b,l target,%r2 -- the 22-bit-displacement branch-and-link (PA2.0).  Used for
// direct calls in the default (short-call) code model: it reaches +-8 MB
// directly, and out-of-range/cross-module targets are resolved through a
// linker/module-loader stub keyed by the R_PARISC_PCREL22F symbol (which is
// what switches %dp for a module->kernel call).  target is bound to Inst so the
// PCREL22F encoder runs; applyFixup/linker scatter in the real displacement.
// %r27 is in the clobber list because this is the form a module's direct call
// takes, and the module loader routes such a call through an import stub that
// loads the callee's data pointer into %r27 on the way -- so the register does
// not survive the call even though nothing here writes it.  LowerCall saves
// and restores the caller's own %dp around it, and without the register named
// here those copies look redundant and are deleted again.  In the narrow ABI
// %r27 is reserved, so saying so costs nothing there.
def BL22 : PARISCInst<(outs), (ins calltarget22:$target),
    "b,l\t$target, %r2", []> {
  bits<26> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target{25-21};
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let Inst{15}    = 1;          // 22-bit form
  let Inst{13}    = 1;          // link = %r2 (b,l)
  let isCall = 1;
  let hasDelaySlot = 1;
  // The stub reads %r27 to find the module's linkage table before replacing it
  // with the callee's, so this both uses and defines it.  Saying only that it
  // is defined leaves the caller's restore looking like a write nothing reads,
  // and it is deleted -- after which a second call's stub indexes the callee's
  // table instead of its own.
  let Uses = [R27];
  let Defs = [R2, R27, R31];
  let Inst{14}    = 0;
  let Inst{1}     = 0;
}

// The same b,l for the narrow ABI on PA2.0, where it is gcc's call too: a bl
// reaches only +-256KB, and a call past that in a large program goes through
// a linker stub, a second taken branch on every call.  %r27 is the narrow
// ABI's reserved %dp, which no stub changes, so unlike BL22 this one leaves it
// alone and dp-relative addresses stay hoistable over the call.  It also
// calls $$dyncall, which jumps to the function in %r22 with %r2 left for the
// return, so the slot is free for the caller rather than "copy %r31,%r2".
let isCodeGenOnly = 1 in
def BL22_NARROW : PARISCInst<(outs), (ins calltarget22:$target),
    "b,l\t$target, %r2", []> {
  bits<26> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target{25-21};
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let Inst{15}    = 1;          // 22-bit form
  let Inst{14}    = 0;
  let Inst{13}    = 1;          // link = %r2 (b,l)
  let Inst{1}     = 0;
  let isCall = 1;
  let hasDelaySlot = 1;
  let Defs = [R2, R31];
}

// b,l,n target,%r2 -- the 22-bit form with the delay slot nullified.  The
// call lowering never asks for it.
let SchedRW = [WriteBranch] in
def BL22_N : PARISCInst<(outs), (ins calltarget22:$target),
    "b,l,n\t$target, %r2", []> {
  bits<26> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target{25-21};
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let Inst{15-13} = 0b101;      // 22-bit form, link = %r2
  let Inst{1}     = 1;
  let isCall = 1;
  let Defs = [R2, R31];
}

// b,l,push target,%r2 and b,l,push,n -- the 22-bit branch and link that also
// pushes the return point onto the branch target stack (PA2.0).  Only
// assembled and disassembled; GNU as takes no other link register.
let SchedRW = [WriteBranch] in
class BLPushForm<bit nullify, string n>
    : PARISCInst<(outs), (ins calltarget22:$target),
                 "b,l,push"#n#"\t$target, %r2", []> {
  bits<26> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target{25-21};
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let Inst{15-13} = 0b100;      // 22-bit form, push
  let Inst{1}     = nullify;
  let isCall = 1;
  let hasDelaySlot = !not(nullify);
  let Defs = [R2, R31];
}
def BL22_PUSH   : BLPushForm<0, "">;
def BL22_PUSH_N : BLPushForm<1, ",n">;

// gate $target, $link -- branch and (conditionally) raise privilege level.
// opcode 0x3a like bl, with ext[15:13]=001 and a PCREL17F target (via
// calltarget's getBranchTarget17OpValue).
let SchedRW = [WriteBranch] in
class GateForm<bit nullify, string n>
    : PARISCInst<(outs), (ins calltarget:$target, GPRC:$link),
                 "gate"#n#"\t$target, $link", []> {
  bits<21> target;
  bits<5>  link;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = link;
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let Inst{15-13} = 0b001;      // gate
  let Inst{1}     = nullify;
  let isBranch = 1;
  let isTerminator = 1;
}
def GATE   : GateForm<0, "">;
def GATE_N : GateForm<1, ",n">;

// PA-RISC millicode ($$mulI, $$divI, etc.) uses bl target,%r31 and returns
// via bv,n r0(%r31). Normal BL uses %r2; millicode callers use %r31.
let isCodeGenOnly = 1 in def BL_MILLICODE : PARISCInst<(outs), (ins calltarget:$target),
    "bl\t$target, %r31", []> {
  bits<21> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = 31;         // link = %r31
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let isCall = 1;
  let Defs = [R2, R31];
}

// A word divide or remainder: bl into $$divI, $$divU, $$remI or $$remU with
// the dividend in %r26 and the divisor in %r25, and the result in %r29.  The
// routines touch only %r1, %r25, %r26, %r29 and the link %r31 (gcc's divsi3
// pattern clobbers the same; libgcc's milli64.S is the source), so this is
// not a call: a function whose only calls are divides needs no frame, and
// nothing else live across one has to move.  A zero divisor traps inside the
// routine, which is the side effect that keeps it where it is.
let isCodeGenOnly = 1, hasSideEffects = 1, Uses = [R25, R26],
    Defs = [R1, R25, R26, R29, R31], SchedRW = [WriteBranch] in
def BL_MILLI_DIV : PARISCInst<(outs), (ins calltarget:$target),
    "bl\t$target, %r31", []> {
  bits<21> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = 31;         // link = %r31
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
}

// Wide, the routines link through %r2 instead (gcc's divsi3 clobbers it in
// place of %r31) and are reached by the 22-bit b,l.  They are 32-bit code
// that shifts the dividend through the whole of %r29, so the high word of the
// result is not an extension of the low one; nothing here says it is.
let isCodeGenOnly = 1, hasSideEffects = 1, Uses = [R25, R26],
    Defs = [R1, R2, R25, R26, R29], SchedRW = [WriteBranch] in
def BL_MILLI_DIV_W : PARISCInst<(outs), (ins calltarget22:$target),
    "b,l\t$target, %r2", []> {
  bits<26> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = target{25-21};
  let Inst{20-16} = target{20-16};
  let Inst{15}    = 1;          // 22-bit form
  let Inst{14}    = 0;
  let Inst{13}    = 1;          // link = %r2 (b,l)
  let Inst{12-2}  = target{12-2};
  let Inst{1}     = 0;
  let Inst{0}     = target{0};
}

// A wide long-call build (a kernel too big for b,l to reach its millicode)
// reaches them as MILLICALL_LONG does, through %r1, which the routines
// clobber anyway; it is no more a call than the b,l.
let isCodeGenOnly = 1, hasSideEffects = 1, Uses = [R25, R26],
    Defs = [R1, R2, R25, R26, R29], SchedRW = [WriteBranch] in
def BL_MILLI_DIV_LONG : Pseudo<(outs), (ins calltarget:$target), "", []>;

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
// $$mulI takes its operands and returns its product in the same registers,
// and is how a word is multiplied when xmpyu, which works in the
// floating-point registers, is not to be used.
let Predicates = [UseSoftFloat] in
def MILLI_MUL : MilliDiv<mul>;
}

// bl target,link and bl,n -- the 17-bit branch and link to any register, as
// hand-written assembly uses it (%r1, %r31 into millicode, ...).  Spelled bl,
// which GNU as reads as the 17-bit form at every level, where b,l to %r2
// takes the 22-bit one from PA2.0 on.  Only assembled and disassembled: bl to
// %r2 and %r31 and b to %r0 are the forms the compiler emits, and the
// disassembler hands every other word here.
let isCodeGenOnly = 1, SchedRW = [WriteBranch] in
class BLLinkForm<bit nullify, string n>
    : PARISCInst<(outs), (ins calltarget:$target, GPRC:$link),
                 "bl"#n#"\t$target, $link", []> {
  bits<21> target;
  bits<5>  link;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = link;
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
  let Inst{15-13} = 0;
  let Inst{1}     = nullify;
  let isCall = 1;
}
def BL_LINK   : BLLinkForm<0, "">;
def BL_LINK_N : BLLinkForm<1, ",n">;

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
def BLR   : BLRbase<0, "">;
def BLR_N : BLRbase<1, ",n">;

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

// Wide-mode long calls.  The kernel (CONFIG_MLONGCALLS) has a >256KB .text, so
// the 17-bit `bl` cannot reach; and 64-bit indirect calls go through a function
// descriptor rather than 32-bit $$dyncall millicode.  Both are custom-expanded
// in PARISCAsmPrinter::emitInstruction.  Kernel text sits at a low, positive
// virtual address (__PAGE_OFFSET=0x40000000), so the absolute code address is
// materializable with ldil/ldo and the shared kernel dp needs no per-call
// reload.
//   CALL_LONG:  ldil L%target,%r1 ; be,l R%target(%sr4,%r1),%sr0,%r31
//               ; copy %r31,%r2
//   CALLR_LONG: ldd 16($target),%r1 ; bve,l (%r1),%r2 ; ldd 24($target),%r27
// CALL_LONG stays within one DSO (same %dp), so it does not switch %r27.
// CALLR_LONG dispatches through a function descriptor whose gp field (offset 24)
// is the callee's %dp; it loads that into %r27 in the branch delay slot so the
// callee (which may live in another module) runs with its own data pointer.  It
// therefore also clobbers %r27, and the caller saves/restores its own %dp
// around the call (see LowerCall).
let isCall = 1, hasDelaySlot = 1, Defs = [R1, R2, R31] in
def CALL_LONG  : Pseudo<(outs), (ins calltarget:$target), "", []>;
let isCall = 1, Defs = [R1, R2, R27, R31] in
def CALLR_LONG : Pseudo<(outs), (ins GPRC64:$target), "", []>;

// Long millicode call ($$divI etc., out of 17-bit reach in a big kernel).
// The hppa64 (PA2.0W) millicode uses the standard call convention: it links via
// %r2 and returns with `bv,n r0(%r2)`, returning its result in %r29.  Expanded
// in the AsmPrinter exactly like CALL_LONG (bve,l (%r1),%r2):
//   ldil L%target,%r1 ; ldo R%target(%r1),%r1 ; bve,l (%r1),%r2 ; nop
let isCall = 1, Defs = [R1, R2, R29] in
def MILLICALL_LONG : Pseudo<(outs), (ins calltarget:$target), "", []>;

// Narrow far calls.  A bl reaches +-256KB, and a linker can put a stub only
// between input sections, so a call further than that into one section can
// reach neither its target nor a stub.  PARISCFarCalls rewrites such calls into
// these, as gcc switches to its long sequences once a call is that far into
// the translation unit.  They are expanded in PARISCAsmPrinter, own their delay
// slots, and use only registers a call is free to clobber: %r1, %r2, %r21,
// %r22 and %r31, and %r19, which the caller restores after any call.
//   FAR_CALL:      the callee's plabel into %r22, then FAR_DYNCALL; or, for a
//                  callee in this module, its address relative to the call
//                  into %r1 and be,l through it.
//   FAR_DYNCALL:   $$dyncall inline, with the function pointer in %r22.
//   FAR_MILLICALL, FAR_MILLI_DIV: the routine's address relative to the call
//                  into %r1 and be,l through it, linking in %r31.
//   FAR_TAIL_CALL: FAR_CALL ending in bv,n rather than be,l.
let isCall = 1, Defs = [R1, R2, R19, R21, R22, R31] in {
def FAR_CALL    : Pseudo<(outs), (ins calltarget:$target), "", []>;
def FAR_DYNCALL : Pseudo<(outs), (ins calltarget:$target), "", []>;
}
let isCall = 1, Defs = [R1, R2, R31] in
def FAR_MILLICALL : Pseudo<(outs), (ins calltarget:$target), "", []>;
let isCodeGenOnly = 1, hasSideEffects = 1, Uses = [R25, R26],
    Defs = [R1, R25, R26, R29, R31] in
def FAR_MILLI_DIV : Pseudo<(outs), (ins calltarget:$target), "", []>;
let isCall = 1, isReturn = 1, isTerminator = 1, isBarrier = 1, Uses = [R2],
    Defs = [R1, R19, R21, R22] in
def FAR_TAIL_CALL : Pseudo<(outs), (ins calltarget:$target), "", []>;
// An indirect tail call, through the function pointer in %r22: FAR_DYNCALL's
// plabel check, then bv,n %r0(%r22).  Not rewritten from anything; lowering
// selects it.
let isCall = 1, isReturn = 1, isTerminator = 1, isBarrier = 1,
    Uses = [R2, R22], Defs = [R19, R22] in
def TAIL_CALL_INDIRECT : Pseudo<(outs), (ins GPRC:$target), "", []>;
// An indirect tail call through a code address, not a plabel, in %r21:
// bv,n %r0(%r21).
let isCall = 1, isReturn = 1, isTerminator = 1, isBarrier = 1,
    Uses = [R2, R21] in
def TAIL_CALL_INDIRECT_CODE : Pseudo<(outs), (ins GPRC:$target), "", []>;

// A branch past even a b,n's reach, from branch relaxation.  Its target's
// address relative to the branch goes into the reserved %r1, so it needs no
// scavenged register and no text relocation:
//   bl .+8,%r1 ; addil L'dest,%r1 ; ldo R'dest(%r1),%r1 ; bv,n %r0(%r1)
let isBranch = 1, isTerminator = 1, isBarrier = 1, isIndirectBranch = 1,
    Defs = [R1] in
def LONG_BRANCH : Pseudo<(outs), (ins brtarget:$dst), "", []>;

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
def BLR0   : BLR0base<0, "">;
def BLR0_N : BLR0base<1, ",n">;

// blr $target, $link to any other link register (assembler only).  The
// disassembler hands it every word the two forms above do not claim.
let isCodeGenOnly = 1, SchedRW = [WriteBranch] in
class BLRLinkForm<bit nul, string sfx>
    : PARISCInst<(outs), (ins GPRC:$target, GPRC:$link),
                 "blr" # sfx # "\t$target, $link", []> {
  bits<5> target;
  bits<5> link;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = link;
  let Inst{20-16} = target;
  let Inst{15-13} = 0b010;      // blr
  let Inst{12-2} = 0;
  let Inst{1} = nul;
  let Inst{0} = 0;
  let isCall = 1;
}
def BLR_LINK   : BLRLinkForm<0, "">;
def BLR_LINK_N : BLRLinkForm<1, ",n">;

// The PA2.0 branch target stack, which blr's word with bit 0 set drives.
// pushnom is pushbts %r0 and clrbts is popbts 0 (which popbts itself may not
// say), and GNU objdump prints those names for those words.  Assembler only,
// and decoded by hand, since each pair shares an encoding.
let isCodeGenOnly = 1, SchedRW = [WriteBranch] in {
def PUSHBTS : PARISCInst<(outs), (ins GPRC:$r), "pushbts\t$r", []> {
  bits<5> r;
  let Inst = 0xe8004001;
  let Inst{20-16} = r;
}
def PUSHNOM : PARISCInst<(outs), (ins), "pushnom", []> {
  let Inst = 0xe8004001;
}
def POPBTS : PARISCInst<(outs), (ins i32imm:$n), "popbts\t$n", []> {
  bits<9> n;
  let Inst = 0xe8004005;
  let Inst{11-3} = n;
}
def CLRBTS : PARISCInst<(outs), (ins), "clrbts", []> {
  let Inst = 0xe8004005;
}
}

// Direct tail call: bl target, %r0 -- r0 is the zero register, so the link
// is discarded and the caller's RP (r2) is reused by the callee for its own
// return.  isReturn=1 makes PEI run emitEpilogue on blocks ending here.
let isCall = 1, isReturn = 1, isTerminator = 1, isBarrier = 1,
    hasDelaySlot = 1, Uses = [R2] in
let isCodeGenOnly = 1 in def TAIL_CALL_DIRECT : PARISCInst<(outs), (ins calltarget:$target),
    "bl\t$target, %r0", []> {
  bits<21> target;
  let Inst{31-26} = 0b111010;   // 0x3a
  let Inst{25-21} = 0;          // link = %r0 (discards the link)
  let Inst{20-16} = target{20-16};
  let Inst{12-2}  = target{12-2};
  let Inst{0}     = target{0};
}

// Branch External Long: be,l off(%srN,%base),%sr0,%r31
// Used for system calls. Links return address into %r31.
// be/be,l absolute 17-bit word target: the encoder returns off>>2 and the
// layouts scatter it into the w1 [20:16] / w2 [12:2] / w [0] fields.
def brtarget17 : Operand<OtherVT> {
  let EncoderMethod = "getAssemble17OpValue";
  let DecoderMethod = "decodeExternal17";
}

def BLE : PARISCInst<(outs), (ins GPRC:$base, spacesel:$sr, brtarget17:$offset,
    nullifyflag:$n), "be,l$n\t$offset($sr$base), %sr0, %r31", []> {
  bits<5> base; bits<3> sr; bits<17> offset; bits<1> n;
  let Inst{31-26} = 0b111001;        // opcode 0x39
  let Inst{25-21} = base;
  let Inst{20-16} = offset{15-11};   // w1
  let Inst{15-13} = sr;
  let Inst{12-3}  = offset{9-0};     // w2 (high 10 bits)
  let Inst{2}     = offset{10};      // w2 (low bit)
  let Inst{1}     = n;
  let Inst{0}     = offset{16};      // w
  let isCall = 1;
  let Defs = [R31];
}

// be off(%srN,base) -- Branch External (no link).  Used by the vdso to jump
// into the syscall gateway.  Same format as be,l but opcode 0x38.
def BE : PARISCInst<(outs), (ins GPRC:$base, spacesel:$sr, brtarget17:$offset,
    nullifyflag:$n), "be$n\t$offset($sr$base)", []> {
  bits<5> base; bits<3> sr; bits<17> offset; bits<1> n;
  let Inst{31-26} = 0b111000;        // opcode 0x38
  let Inst{25-21} = base;
  let Inst{20-16} = offset{15-11};   // w1
  let Inst{15-13} = sr;
  let Inst{12-3}  = offset{9-0};     // w2 (high 10 bits)
  let Inst{2}     = offset{10};      // w2 (low bit)
  let Inst{1}     = n;
  let Inst{0}     = offset{16};      // w
  let isBranch = 1;
  let isIndirectBranch = 1;
  let isTerminator = 1;
  let isBarrier = 1;
}

//===----------------------------------------------------------------------===//
// Integer arithmetic (register-register)
//===----------------------------------------------------------------------===//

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
def ADD : ALUrrC<"add", add, 0x18> { let Pattern = []; }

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

// sext i32 -> i64: the value is already in a 64-bit register (i32 promoted), so
// sign-extend its low 32 bits.
def : Pat<(i64 (sext_inreg GPRC64:$src, i32)), (SEXTD32 GPRC64:$src)>;
// Only GlobalISel selects the byte and halfword forms: the other path expands
// them to shifts first.
def : Pat<(i64 (sext_inreg GPRC64:$src, i8)), (SEXTD8 GPRC64:$src)>;
def : Pat<(i64 (sext_inreg GPRC64:$src, i16)), (SEXTD16 GPRC64:$src)>;

// zext i32 -> i64 appears as an AND with the low-32 mask; extract-unsigned the
// low 32 bits instead of materializing the 0xFFFFFFFF constant.
def : Pat<(i64 (and GPRC64:$src, (i64 4294967295))), (ZEXTD32 GPRC64:$src)>;
// Any other mask of the low N bits is an extrd,u of them.
foreach N = !listremove(!range(1, 64), [32]) in
def : Pat<(i64 (and GPRC64:$src, (i64 !sub(!shl(1, N), 1)))),
          (EXTRDU64 GPRC64:$src, 63, N)>;

// zero_extend/sign_extend of an i32 register (GPRC) to i64: reinterpret in a
// 64-bit register, then extract-unsigned/signed the low 32 bits.
def : Pat<(i64 (zext GPRC:$src)),
          (ZEXTD32 (COPY_TO_REGCLASS GPRC:$src, GPRC64))>;
def : Pat<(i64 (sext GPRC:$src)),
          (SEXTD32 (COPY_TO_REGCLASS GPRC:$src, GPRC64))>;

// i32 and i64 occupy the same physical registers, so trunc/anyext between them
// is just a register-class reinterpretation (the copy coalesces away).  Wide
// only: narrow, GlobalISel's i64 is a register pair, and the instruction
// selector takes its low word.
let Predicates = [IsWide] in {
def : Pat<(i32 (trunc GPRC64:$src)), (COPY_TO_REGCLASS GPRC64:$src, GPRC)>;
def : Pat<(i64 (anyext GPRC:$src)),  (COPY_TO_REGCLASS GPRC:$src, GPRC64)>;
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

//===----------------------------------------------------------------------===//
// Add-immediate (LDO) and load-immediate-left (LDIL)
//===----------------------------------------------------------------------===//

// ldo imm14(base), dst   -- dst = base + sext(imm14)
let isReMaterializable = 1, hasSideEffects = 0 in
def LDO : PARISCInst<(outs GPRC:$rd), (ins GPRC:$rb, disp16:$imm),
    "ldo\t$imm($rb), $rd", []> {
  bits<5>  rd;
  bits<5>  rb;
  bits<16> imm;
  let Inst{31-26} = 0b001101;   // 0x0d
  let Inst{25-21} = rb;
  let Inst{20-16} = rd;
  let Inst{15-0}  = imm;
}

// ldil imm21, dst   -- loads upper 21 bits
let isReMaterializable = 1, hasSideEffects = 0 in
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
let isCodeGenOnly = 1, isReMaterializable = 1, hasSideEffects = 0 in {
def LDO64 : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$rb, simm14_64:$imm),
    "ldo\t$imm($rb), $rd", []> {
  bits<5>  rd;
  bits<5>  rb;
  bits<14> imm;
  let Inst{31-26} = 0b001101;   // 0x0d
  let Inst{25-21} = rb;
  let Inst{20-16} = rd;
  let Inst{15-14} = 0;
  let Inst{13-0}  = imm;
}

def LDIL64 : PARISCInst<(outs GPRC64:$rd), (ins simm21:$imm),
    "ldil\t$imm, $rd", []> {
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

// mfctl %cr27, dst -- read thread pointer (control register 27)
def MFCTL_CR27 : PARISCInst<(outs GPRC:$dst), (ins),
    "mfctl\t%cr27, $dst",
    [(set GPRC:$dst, (PARISCtlstp))]> {
  bits<5> dst;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = 27;         // %cr27
  let Inst{11-5}  = 0x45;
  let Inst{4-0}   = dst;
  let Inst{20-12} = 0;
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

// Cache/TLB flush ops (fdc/fic/pdc/fdce/fice) -- opcode 0x01, register-indexed:
// x in [20:16], base in [25:21], space register in [15:13], op-specific ext
// bits, modify bit5.  The parser supplies the ext value and modify flag.
let isCodeGenOnly = 1 in def CACHE_OP : PARISCInst<(outs),
    (ins GPRC:$x, spacesel0:$sr, GPRC:$b, cacheop:$ext, modifyflag:$m),
    "$ext$m\t$x($sr$b)", []> {
  bits<5> x; bits<3> sr; bits<5> b; bits<13> ext; bits<1> m;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = b;
  let Inst{20-16} = x;
  let Inst{15-13} = sr;
  let Inst{12-6}  = ext{12-6};
  let Inst{5}     = m;
}

// fdc d(sr,b) -- PA2.0's displacement form of fdc: bit 13 set, the 5-bit
// displacement where the index goes, and a 2-bit space field.  The parser
// picks it for a number from .level 2.0 on, as GNU as does; below that the
// number is the index register.  It is decoded by hand with the rest of
// opcode one.
let isCodeGenOnly = 1 in def FDC_DISP : PARISCInst<(outs),
    (ins imm5:$d, spacesel2:$s, GPRC:$b), "fdc\t$d($s$b)", []> {
  bits<5> d; bits<2> s; bits<5> b;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = b;
  let Inst{20-16} = d;
  let Inst{15-14} = s;
  let Inst{13-6}  = 0b11001010;
  let Inst{5-0}   = 0;
}

// Short/absolute stores (stbs/sths/stws/stwas [,ma/,mb]) -- opcode 0x03.
// The parser packs the size/absolute/modify/pre bits into $ext; the emitter
// adds base[25:21], source[20:16], space[15:14] and the 5-bit displacement.
let isCodeGenOnly = 1 in def STORE_SHORT : PARISCInst<(outs),
    (ins GPRC:$r, spacesel2:$s, GPRC:$b, imm5:$off, shortmemop:$ext),
    "$ext\t$r, $off($s$b)", []> {
  bits<5> r; bits<2> s; bits<5> b; bits<5> off; bits<14> ext;
  let Inst{31-26} = 0b000011;
  let Inst{25-21} = b;
  let Inst{20-16} = r;
  let Inst{15-14} = s;
  let Inst{13-5}  = ext{13-5};
  let Inst{4-0}   = off;
}

// Short-displacement loads with a space register (ldw/ldh/ldb off(sr,b)) --
// opcode 0x03, bit12=1.  $ext carries ext4<<6 (ldb 0, ldh 1, ldw 2).
let isCodeGenOnly = 1 in def LOAD_SHORT : PARISCInst<(outs GPRC:$t),
    (ins spacesel2:$s, GPRC:$b, imm5:$off, shortmemop:$ext),
    "$ext\t$off($s$b), $t", []> {
  bits<5> t; bits<2> s; bits<5> b; bits<5> off; bits<14> ext;
  let Inst{31-26} = 0b000011;
  let Inst{25-21} = b;
  let Inst{20-16} = off;
  let Inst{15-14} = s;
  let Inst{13}    = ext{13};
  let Inst{12}    = 1;
  let Inst{11-5}  = ext{11-5};
  let Inst{4-0}   = t;
}

// Register-indexed loads (ldwx/ldbx/ldhx/ldwax [,s/,m]) -- opcode 0x03.
// The parser packs ext4/shift/modify into $ext; the emitter adds base[25:21],
// index[20:16], space[15:14] and target[4:0].
let isCodeGenOnly = 1 in def LOAD_INDEXED : PARISCInst<(outs GPRC:$t),
    (ins GPRC:$x, spacesel2:$s, GPRC:$b, indexedloadop:$ext),
    "$ext\t$x($s$b), $t", []> {
  bits<5> t; bits<2> s; bits<5> b; bits<5> x; bits<14> ext;
  let Inst{31-26} = 0b000011;
  let Inst{25-21} = b;
  let Inst{20-16} = x;
  let Inst{15-14} = s;
  let Inst{13-5}  = ext{13-5};
  let Inst{4-0}   = t;
}

// FP double load/store, register-indexed (flddx/fstdx) -- opcode 0x0b:
// base[25:21], index[20:16], space[15:14], store bit9, fr[4:0].
// Word load/store with base modify, 14-bit displacement (opcode 0x13 / 0x1b),
// or 16-bit in wide mode.
let SchedRW = [WriteLoad] in
class LoadWordM<string mnem, bits<6> opc, dag Outs = (outs GPRC:$t)>
    : PARISCInst<Outs, (ins GPRC:$b, disp16_m:$off),
                 mnem # "\t$off($b), $t", []> {
  bits<5> t; bits<5> b; bits<16> off;
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = t;
  let Inst{15-0} = off;
}
let SchedRW = [WriteStore] in
class StoreWordM<string mnem, bits<6> opc, dag Outs = (outs)>
    : PARISCInst<Outs, (ins GPRC:$rs, GPRC:$b, disp16_m:$off),
                 mnem # "\t$rs, $off($b)", []> {
  bits<5> rs; bits<5> b; bits<16> off;
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = rs;
  let Inst{15-0} = off;
}
// Word load/store short base-modify (opcode 0x03, bit12, ext sub-op, modify bit5).
let SchedRW = [WriteLoad] in
class LoadShortM<bits<2> size, bit pre, string mnem,
                 dag Outs = (outs GPRC:$t)>
    : PARISCInst<Outs, (ins GPRC:$b, imm5:$off),
                 mnem # "\t$off($b), $t", []> {
  bits<5> t; bits<5> b; bits<5> off;
  let Inst{31-26} = 0b000011; let Inst{25-21} = b; let Inst{20-16} = off;
  // Bit 8 is the high bit of the size field, zero for these; leaving it open
  // let the store-bytes forms decode as one of these instead.
  let Inst{13} = pre; let Inst{12} = 1; let Inst{8} = 0; let Inst{7-6} = size;
  let Inst{5} = 1;
  let Inst{9} = 0;
  let Inst{4-0} = t; let mayLoad = 1;
}
class LoadWordShortM<bit pre, string mnem> : LoadShortM<0b10, pre, mnem>;
let SchedRW = [WriteStore] in
class StoreShortM<bits<2> size, bit pre, string mnem, dag Outs = (outs)>
    : PARISCInst<Outs, (ins GPRC:$rs, GPRC:$b, imm5:$off),
                 mnem # "\t$rs,$off($b)", []> {
  bits<5> rs; bits<5> b; bits<5> off;
  let Inst{31-26} = 0b000011; let Inst{25-21} = b; let Inst{20-16} = rs;
  let Inst{13} = pre; let Inst{12} = 1; let Inst{9} = 1; let Inst{8} = 0;
  let Inst{7-6} = size;
  let Inst{5} = 1; let Inst{4-0} = off; let mayStore = 1;
}
class StoreWordShortM<bit pre, string mnem> : StoreShortM<0b10, pre, mnem>;
// FP base-modify (opcode 0x09 word / 0x0b double, bit12 short form, store bit9,
// modify bit5).
// Bit 6 is the right half of a word register.
class FPShortM<bits<6> opc, bit pre, bit store, string asm, dag outs, dag ins>
    : PARISCInst<outs, ins, asm, []> {
  bits<6> fr; bits<5> b; bits<5> off;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let mayLoad = !not(store); let mayStore = store;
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
multiclass FPIdxForms<bits<6> opc, bit store, string mnem, RegisterClass RC,
                      bit word> {
  foreach f = 0...3 in {
    defvar sc = !and(f, 1);
    defvar m = !srl(f, 1);
    defvar suffix = !cond(!eq(f, 1): ",s", !eq(f, 2): ",m", !eq(f, 3): ",sm",
                          true: "");
    defvar name = mnem # suffix;
    def !toupper(!subst(",", "_", suffix)) : FPIdx<opc, store, sc, m, word,
                     !if(store, name # "\t$fr, $x($s$b)",
                                name # "\t$x($s$b), $fr"),
                     !if(store, (outs), (outs RC:$fr)),
                     !if(store, (ins RC:$fr, GPRC:$x, spacesel2:$s, GPRC:$b),
                                (ins GPRC:$x, spacesel2:$s, GPRC:$b))>;
  }
}

defm FLDDX : FPIdxForms<0b001011, 0, "flddx", FPR64, 0>;
defm FSTDX : FPIdxForms<0b001011, 1, "fstdx", FPR64, 0>;
defm FLDWX : FPIdxForms<0b001001, 0, "fldwx", FPR32, 1>;
defm FSTWX : FPIdxForms<0b001001, 1, "fstwx", FPR32, 1>;

// cmpiclr/comiclr im, r, t -- compare immediate and clear (assembler only).
// opcode 0x24, r[25:21], t[20:16], cond bits in [15:12], 11-bit signed imm.
// cmpiclr,cond im, r, t -- opcode 0x24, r[25:21], t[20:16], cond[15:12], d[11]
// (,* in PA2.0), im[10:0].
def CMPICLR : PARISCInst<(outs GPRC:$t), (ins imm11:$im, GPRC:$r, condimm:$cond),
    "cmpiclr$cond\t$im, $r, $t", []> {
  bits<5>  t;
  bits<11> im;
  bits<5>  r;
  bits<16> cond;
  let Inst{31-26} = 0b100100;   // 0x24
  let Inst{25-21} = r;
  let Inst{20-16} = t;
  let Inst{15-12} = cond{15-12};
  let Inst{11}    = cond{4};
  let Inst{10-0}  = im;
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
let Defs = [CARRY] in
def SHLADD : SHLADDbase<0b01, "">;
let SchedRW = [WriteALU] in {
def SHLADD_L : SHLADDbase<0b10, "l">;
let Defs = [CARRY] in
def SHLADD_TSV : SHLADDbase<0b11, "o">;
}
// In wide mode the addition is 64 bits whatever the d bit, which only chooses
// the width of the condition.  isCodeGenOnly: bit-identical to SHLADD_L.
let isCodeGenOnly = 1, SchedRW = [WriteALU] in
def SHLADD_L64 : SHLADDbase<0b10, "l", GPRC64>;

// subi/addi im, rs, rd with a compare-condition (assembler only): opcode
// 0x25/0x2d, rs[25:21], rd[20:16], cond[15:12], 11-bit signed immediate.
// Bit 11 is ,tsv, trap on signed overflow; addi's opcode 0x2c is addi,tc, trap
// on the condition.
let SchedRW = [WriteALU] in
class SUBADDI_CC<string mnem, bits<6> op, bit tsv = 0>
    : PARISCInst<(outs GPRC:$rd), (ins imm11:$im, GPRC:$rs, condimm:$cond),
                 mnem # "$cond\t$im, $rs, $rd", []> {
  bits<5>  rd;
  bits<11> im;
  bits<5>  rs;
  bits<16> cond;
  let Inst{31-26} = op;
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{15-12} = cond{15-12};
  let Inst{11}    = tsv;
  let Inst{10-0}  = im;
}
let Defs = [CARRY] in {
def SUBI_CC        : SUBADDI_CC<"subi", 0b100101>;          // 0x25
def SUBI_TSV_CC    : SUBADDI_CC<"subi,tsv", 0b100101, 1>;
def ADDI_CC        : SUBADDI_CC<"addi", 0b101101>;          // 0x2d
def ADDI_TSV_CC    : SUBADDI_CC<"addi,tsv", 0b101101, 1>;
def ADDI_TC_CC     : SUBADDI_CC<"addi,tc", 0b101100>;       // 0x2c
def ADDI_TC_TSV_CC : SUBADDI_CC<"addi,tc,tsv", 0b101100, 1>;
}

// shrpw/shrpd r1, r2, sa, t -- shift the pair r1:r2 right by sa, which is
// %sar or a constant.  opcode 0x34, r2[25:21], r1[20:16], cond[15:13],
// target[4:0].  The %sar forms clear bits 12-10 and bit 9 says doubleword;
// the constant forms hold the complement of the shift, 31-sa at [9:5] for a
// word and 63-sa scattered to [11] and [9:5] for a doubleword.
let SchedRW = [WriteShift] in
class ShiftPair<bit dw, bit var, dag pos, string posstr>
    : PARISCInst<(outs GPRC:$t),
                 !con((ins GPRC:$r1, GPRC:$r2), pos,
                      !if(dw, (ins extractcond64:$cc), (ins extractcond:$cc))),
                 !if(dw, "shrpd", "shrpw") # "$cc\t$r1, $r2, " # posstr #
                     ", $t", []> {
  bits<5> t; bits<5> r1; bits<5> r2; bits<3> cc;
  let Inst{31-26} = 0b110100;   // 0x34
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = cc;
  let Inst{4-0}   = t;
  let Uses = !if(var, [SAR], []);
}
class ShiftPairSAR<bit dw> : ShiftPair<dw, 1, (ins), "%sar"> {
  let Inst{12-10} = 0;
  let Inst{9}     = dw;
  let Inst{8-5}   = 0;
}
def SHRPW_SAR : ShiftPairSAR<0>;
def SHRPD_SAR : ShiftPairSAR<1>;
def SHRPW_I : ShiftPair<0, 0, (ins deppos:$sa), "$sa"> {
  bits<5> sa;
  let Inst{12-11} = 0b01;
  let Inst{10}    = 0;
  let Inst{9-5}   = sa;
}
def SHRPD_I : ShiftPair<1, 0, (ins dcpos:$sa), "$sa"> {
  bits<6> sa;
  let Inst{12}    = 0;
  let Inst{11}    = sa{5};
  let Inst{10}    = 1;
  let Inst{9-5}   = sa{4-0};
}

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
def SHD : ShiftPairCG<GPRC, (ins deppos:$sa), "shd\t$r1, $r2, $sa, $t"> {
  bits<5> sa;
  let Inst{12-10} = 0b010;
  let Inst{9-5}   = sa;
}
def SHRPD64_I : ShiftPairCG<GPRC64, (ins dcpos:$sa),
                            "shrpd\t$r1, $r2, $sa, $t"> {
  bits<6> sa;
  let Inst{12}    = 0;
  let Inst{11}    = sa{5};
  let Inst{10}    = 1;
  let Inst{9-5}   = sa{4-0};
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

// The doubleword load and store with base modify and a long displacement.
// There is no separate opcode as there is for words: the displacement must be
// doubleword aligned, which leaves bits 3 and 2 of the field free to say that
// the base is modified and whether before or after.  PA 2.0W gives the
// displacement bits 15-14 as well; narrow mode keeps a space register there,
// which the _SR forms name.
class LoadDoubleM<bit pre, string mnem>
    : PARISCInst<(outs GPRC:$rd), (ins GPRC:$base, disp16_d:$off),
                 mnem # "\t$off($base), $rd", []> {
  bits<5>  rd;
  bits<5>  base;
  bits<16> off;
  let Inst{31-26} = 0b010100;   // 0x14
  let Inst{25-21} = base;
  let Inst{20-16} = rd;
  let Inst{15-0}  = off;
  let Inst{3}     = 1;          // modify
  let Inst{2}     = pre;
  let Inst{1}     = 0;          // 1 is fldd/fstd
  let mayLoad = 1;
}
class StoreDoubleM<bit pre, string mnem>
    : PARISCInst<(outs), (ins GPRC:$rs, GPRC:$base, disp16_d:$off),
                 mnem # "\t$rs, $off($base)", []> {
  bits<5>  rs;
  bits<5>  base;
  bits<16> off;
  let Inst{31-26} = 0b011100;   // 0x1c
  let Inst{25-21} = base;
  let Inst{20-16} = rs;
  let Inst{15-0}  = off;
  let Inst{3}     = 1;          // modify
  let Inst{2}     = pre;
  let Inst{1}     = 0;          // 1 is fldd/fstd
  let mayStore = 1;
}
def LDD_MA_LONG : LoadDoubleM<0, "ldd,ma">;
def LDD_MB_LONG : LoadDoubleM<1, "ldd,mb">;
def STD_MA_LONG : StoreDoubleM<0, "std,ma">;
def STD_MB_LONG : StoreDoubleM<1, "std,mb">;


// syncdma -- synchronize DMA (fixed encoding).
def SYNCDMA : PARISCInst<(outs), (ins), "syncdma", []> { let Inst = 0x00100400; }

// lci x(b), t -- load coherence index (opcode 0x01, ext 0x1300).
def LCI : PARISCInst<(outs GPRC:$t), (ins GPRC:$x, spacesel0:$s, GPRC:$b),
    "lci\t$x($s$b), $t", []> {
  bits<5> t; bits<5> x; bits<3> s; bits<5> b;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = b;
  let Inst{20-16} = x;
  // Data-side only: the assembler takes %sr0-%sr3, whose field leaves bit 13
  // clear, and GNU as refuses it set.
  let Inst{15-14} = s{2-1};
  let Inst{13}    = 0;
  let Inst{12}    = 1;
  let Inst{11-10} = 0;
  let Inst{9}     = 1;
  let Inst{8}     = 1;          // 0x1300
  // Pinned so the decoder does not read the unset bits as don't-care and
  // claim the cache and probe operations that share the sub-opcode field.
  let Inst{7-6}   = 0;
  let Inst{5}     = 0;
  let Inst{4-0}   = t;
}

// lpa x(s,b), t -- load physical address, the same shape as lci with one more
// sub-opcode bit.  The kernel's cache flushing uses it to find out whether a
// page is present before touching it.
class LpaOp<bit m, string asmstr>
    : PARISCInst<(outs GPRC:$t), (ins GPRC:$x, spacesel0:$s, GPRC:$b),
                 asmstr#"\t$x($s$b), $t", []> {
  bits<5> t; bits<5> x; bits<3> s; bits<5> b;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = b;
  let Inst{20-16} = x;
  // Data-side only: the assembler takes %sr0-%sr3, whose field leaves bit 13
  // clear, and GNU as refuses it set.
  let Inst{15-14} = s{2-1};
  let Inst{13}    = 0;
  let Inst{12}    = 1;
  let Inst{11-10} = 0;
  let Inst{9}     = 1;
  let Inst{8}     = 1;
  let Inst{7}     = 0;
  let Inst{6}     = 1;
  let Inst{5}     = m;          // ,m: modify the base by the index
  let Inst{4-0}   = t;
}
def LPA   : LpaOp<0, "lpa">;
let SchedRW = [WriteALU] in
def LPA_M : LpaOp<1, "lpa,m">;

// ldsid (s,b), t -- load space identifier.  The space field is two bits.
let SchedRW = [WriteALU] in
def LDSID : PARISCInst<(outs GPRC:$t), (ins spacesel2:$s, GPRC:$b),
    "ldsid\t($s$b), $t", []> {
  bits<5> t; bits<2> s; bits<5> b;
  let Inst{31-26} = 0b000000;
  let Inst{25-21} = b;
  let Inst{20-16} = 0;
  let Inst{15-14} = s;
  let Inst{13-5}  = 0x085;
  let Inst{4-0}   = t;
}

// stwm/ldwm -- store/load word with base modify, 14-bit displacement.
// stwm: opcode 0x1b, b[25:21], rs[20:16]; ldwm: opcode 0x13, b[25:21], t[20:16].
def STWM : StoreWordM<"stw${off:M}", 0b011011>;
def LDWM : LoadWordM<"ldw${off:M}", 0b010011>;

// ldwm and stwm modify after the access when the displacement is >= 0 and
// before it when it is < 0.  PA 2.0's ldw and stw with base modify, which
// share fldw's and fstw's opcodes with bit 2 set, do the reverse, so ldw,mb
// with a displacement >= 0 and ldw,ma with one < 0 have an encoding.
let SchedRW = [WriteLoad] in
def LDW_M20 : PARISCInst<(outs GPRC:$t), (ins GPRC:$b, disp16_wm:$off),
                         "ldw${off:m}\t$off($b), $t", []> {
  bits<5> t; bits<5> b; bits<16> off;
  let Inst{31-26} = 0b010111; let Inst{25-21} = b; let Inst{20-16} = t;
  let Inst{15-0} = off; let Inst{2} = 1; let Inst{1} = 0;
  let mayLoad = 1;
}
let SchedRW = [WriteStore] in
def STW_M20 : PARISCInst<(outs), (ins GPRC:$rs, GPRC:$b, disp16_wm:$off),
                         "stw${off:m}\t$rs, $off($b)", []> {
  bits<5> rs; bits<5> b; bits<16> off;
  let Inst{31-26} = 0b011111; let Inst{25-21} = b; let Inst{20-16} = rs;
  let Inst{15-0} = off; let Inst{2} = 1; let Inst{1} = 0;
  let mayStore = 1;
}

// Probe access (prober/proberi/probew/probewi) -- opcode 0x01, `(sr,b),priv,t`.
// $flags packs the immediate-priv bit13 and write bit6; fixed bits 0x1180.
let isCodeGenOnly = 1 in def PROBE_I : PARISCInst<(outs GPRC:$t),
    (ins spacesel2:$sr, GPRC:$b, i32imm:$priv, probeop:$flags),
    "$flags\t($sr$b), $priv, $t", []> {
  bits<5> t; bits<2> sr; bits<5> b; bits<5> priv; bits<14> flags;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = b;
  let Inst{20-16} = priv;
  let Inst{15-14} = sr;
  let Inst{13}    = flags{13};
  let Inst{12}    = 1;
  let Inst{8}     = 1;
  let Inst{7}     = 1;          // 0x1180
  let Inst{6}     = flags{6};
  let Inst{4-0}   = t;
}
let isCodeGenOnly = 1 in def PROBE_R : PARISCInst<(outs GPRC:$t),
    (ins spacesel2:$sr, GPRC:$b, GPRC:$rpriv, probeop:$flags),
    "$flags\t($sr$b), $rpriv, $t", []> {
  bits<5> t; bits<2> sr; bits<5> b; bits<5> rpriv; bits<14> flags;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = b;
  let Inst{20-16} = rpriv;
  let Inst{15-14} = sr;
  let Inst{13}    = flags{13};
  let Inst{12}    = 1;
  let Inst{8}     = 1;
  let Inst{7}     = 1;
  let Inst{6}     = flags{6};
  let Inst{4-0}   = t;
}

// TLB insert address/protection (idtlba/idtlbp/iitlba/iitlbp) -- opcode 0x01,
// `r,(sr,b)`: base[25:21], r[20:16], space[15:13], $ext = data(bit12)+addr(bit6).
let isCodeGenOnly = 1 in def TLB_INSERT : PARISCInst<(outs),
    (ins GPRC:$r, spacesel0:$sr, GPRC:$b, tlbinsertop:$ext),
    "$ext\t$r, ($sr$b)", []> {
  bits<5> r; bits<3> sr; bits<5> b; bits<13> ext;
  let Inst{31-26} = 0b000001;
  let Inst{25-21} = b;
  let Inst{20-16} = r;
  let Inst{15-13} = sr;
  let Inst{12-0}  = ext;
}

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

// FP double load/store with base modify (,ma = post, ,mb = pre) -- assembler.
def FLDD_MA : FPDblM<0, 0, "fldd,ma\t$off($b), $fr",
                    (outs FPR64:$fr), (ins GPRC:$b, imm5:$off)>;
def FLDD_MB : FPDblM<1, 0, "fldd,mb\t$off($b), $fr",
                    (outs FPR64:$fr), (ins GPRC:$b, imm5:$off)>;
def FSTD_MA : FPDblM<0, 1, "fstd,ma\t$fr, $off($b)",
                    (outs), (ins FPR64:$fr, GPRC:$b, imm5:$off)>;
def FSTD_MB : FPDblM<1, 1, "fstd,mb\t$fr, $off($b)",
                    (outs), (ins FPR64:$fr, GPRC:$b, imm5:$off)>;

// FP word load/store with base modify -- assembler.
class FPWordM<bit pre, bit store, string asm, dag outs, dag ins>
    : FPShortM<0b001001, pre, store, asm, outs, ins>;
def FLDW_MA : FPWordM<0, 0, "fldw,ma\t$off($b), $fr",
                      (outs FPR32:$fr), (ins GPRC:$b, imm5:$off)>;
def FLDW_MB : FPWordM<1, 0, "fldw,mb\t$off($b), $fr",
                      (outs FPR32:$fr), (ins GPRC:$b, imm5:$off)>;
def FSTW_MA : FPWordM<0, 1, "fstw,ma\t$fr, $off($b)",
                      (outs), (ins FPR32:$fr, GPRC:$b, imm5:$off)>;
def FSTW_MB : FPWordM<1, 1, "fstw,mb\t$fr, $off($b)",
                      (outs), (ins FPR32:$fr, GPRC:$b, imm5:$off)>;

// The forms above as code generation uses them, with the write of the base
// that the assembler has no use for.  PARISCBaseModify makes them, after
// register allocation, from a load or store and an ldo.
let isCodeGenOnly = 1, hasSideEffects = 0, Constraints = "$b = $wb" in {
let SchedRW = [WriteBaseMod, WriteFPLoad] in {
def FLDD_MA_WB : FPDblM<0, 0, "fldd,ma\t$off($b), $fr",
                        (outs GPRC:$wb, FPR64:$fr), (ins GPRC:$b, imm5:$off)>;
def FLDD_MB_WB : FPDblM<1, 0, "fldd,mb\t$off($b), $fr",
                        (outs GPRC:$wb, FPR64:$fr), (ins GPRC:$b, imm5:$off)>;
def FLDW_MA_WB : FPWordM<0, 0, "fldw,ma\t$off($b), $fr",
                         (outs GPRC:$wb, FPR32:$fr), (ins GPRC:$b, imm5:$off)>;
def FLDW_MB_WB : FPWordM<1, 0, "fldw,mb\t$off($b), $fr",
                         (outs GPRC:$wb, FPR32:$fr), (ins GPRC:$b, imm5:$off)>;
}
let SchedRW = [WriteBaseMod, WriteFPStore] in {
def FSTD_MA_WB : FPDblM<0, 1, "fstd,ma\t$fr, $off($b)",
                        (outs GPRC:$wb), (ins FPR64:$fr, GPRC:$b, imm5:$off)>;
def FSTD_MB_WB : FPDblM<1, 1, "fstd,mb\t$fr, $off($b)",
                        (outs GPRC:$wb), (ins FPR64:$fr, GPRC:$b, imm5:$off)>;
def FSTW_MA_WB : FPWordM<0, 1, "fstw,ma\t$fr, $off($b)",
                         (outs GPRC:$wb), (ins FPR32:$fr, GPRC:$b, imm5:$off)>;
def FSTW_MB_WB : FPWordM<1, 1, "fstw,mb\t$fr, $off($b)",
                         (outs GPRC:$wb), (ins FPR32:$fr, GPRC:$b, imm5:$off)>;
}
}

// zdep with a condition completer (assembler only): cc in bits[15:13].
let isCodeGenOnly = 1 in def ZDEP_CC : PARISCInst<(outs GPRC:$rd),
    (ins GPRC:$rs, deppos:$p, deplen:$len, extractcond:$cc),
    "zdep$cc\t$rs, $p, $len, $rd", []> {
  bits<5> rd; bits<5> rs; bits<5> p; bits<5> len; bits<3> cc;
  let Inst{31-26} = 0b110101;
  let Inst{25-21} = rd;
  let Inst{20-16} = rs;
  let Inst{15-13} = cc;
  let Inst{11}    = 1;
  let Inst{9-5}   = p;
  let Inst{4-0}   = len;
}

// Deposit (merge) register/immediate into a field of the target -- assembler.
// depw:  opcode 0x35, t[25:21], r[20:16], cc[15:13], bits[11:10]=11,
//        cpos=31-p in [9:5], clen=32-len in [4:0].
// depwi: same with bit12=1 and a 5-bit signed immediate in [20:16].
def DEPW  : PARISCInst<(outs GPRC:$t),
    (ins GPRC:$r, deppos:$p, deplen:$len, extractcond:$cc, depnotz:$z),
    "depw$z$cc\t$r, $p, $len, $t", []> {
  bits<5> t; bits<5> r; bits<5> p; bits<5> len; bits<3> cc; bits<1> z;
  let Inst{31-26} = 0b110101;
  let Inst{25-21} = t;
  let Inst{20-16} = r;
  let Inst{15-13} = cc;
  let Inst{11}    = 1;
  let Inst{10}    = z;          // encoder supplies NOT-z
  let Inst{9-5}   = p;
  let Inst{4-0}   = len;
}
def DEPWI : PARISCInst<(outs GPRC:$t),
    (ins imm5:$im, deppos:$p, deplen:$len, extractcond:$cc, depnotz:$z),
    "depwi$z$cc\t$im, $p, $len, $t", []> {
  bits<5> t; bits<5> im; bits<5> p; bits<5> len; bits<3> cc; bits<1> z;
  let Inst{31-26} = 0b110101;
  let Inst{25-21} = t;
  let Inst{20-16} = im;
  let Inst{15-13} = cc;
  let Inst{12}    = 1;
  let Inst{11}    = 1;
  let Inst{10}    = z;
  let Inst{9-5}   = p;
  let Inst{4-0}   = len;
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
def DEP : DepCG<(ins GPRC:$src, GPRC:$r, deppos:$p, deplen:$len),
                "dep\t$r, $p, $len, $t"> {
  bits<5> r;
  let Inst{20-16} = r;
  let Inst{12}    = 0;
}
def DEPI : DepCG<(ins GPRC:$src, imm5:$im, deppos:$p, deplen:$len),
                 "depi\t$im, $p, $len, $t"> {
  bits<5> im;
  let Inst{20-16} = im;
  let Inst{12}    = 1;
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
def DEPDI64 : DepD64CG<1, (ins GPRC64:$src, imm5:$im, depdpos:$p, shlen6:$len),
                       "depdi\t$im, $p, $len, $t"> {
  bits<5> im;
  let Inst{20-16} = im;
}
}

// 64-bit extract (extrd,u / extrd,s) -- opcode 0x36.  pos is scattered directly
// and clen=64-len; bit10 selects signed.  cond in [15:13].
def EXTRD : PARISCInst<(outs),
    (ins GPRC:$r, GPRC:$t, xdpos:$p, dclen:$len, extractcond64:$cc,
     signcompleter:$sgn),
    "extrd$sgn$cc\t$r, $p, $len, $t", []> {
  bits<5> r; bits<5> t; bits<6> p; bits<6> len; bits<3> cc; bits<1> sgn;
  let Inst{31-26} = 0b110110;   // 0x36
  let Inst{25-21} = r;
  let Inst{20-16} = t;
  let Inst{15-13} = cc;
  let Inst{12}    = len{5};
  let Inst{11}    = p{5};
  let Inst{10}    = sgn;
  let Inst{9-6}   = p{4-1};
  let Inst{5}     = p{0};
  let Inst{4-0}   = len{4-0};
}

// 64-bit deposit (depd/depdi) -- opcode 0x3c/0x3d.  cpos=63-p and clen=64-len
// are scattered across the word; bit10 is the merge (0 for ,z) bit.
def DEPD  : PARISCInst<(outs GPRC:$t),
    (ins GPRC:$r, dcpos:$p, dclen:$len, extractcond64:$cc, depnotz:$z),
    "depd$z$cc\t$r, $p, $len, $t", []> {
  bits<5> t; bits<5> r; bits<6> p; bits<6> len; bits<3> cc; bits<1> z;
  let Inst{31-26} = 0b111100;   // 0x3c
  let Inst{25-21} = t;
  let Inst{20-16} = r;
  let Inst{15-13} = cc;
  let Inst{12}    = len{5};
  let Inst{11}    = p{5};
  let Inst{10}    = z;
  let Inst{9-6}   = p{4-1};
  let Inst{5}     = p{0};
  let Inst{4-0}   = len{4-0};
}
def DEPDI : PARISCInst<(outs GPRC:$t),
    (ins imm5:$im, dcpos:$p, dclen:$len, extractcond64:$cc, depnotz:$z),
    "depdi$z$cc\t$im, $p, $len, $t", []> {
  bits<5> t; bits<5> im; bits<6> p; bits<6> len; bits<3> cc; bits<1> z;
  let Inst{31-26} = 0b111101;   // 0x3d
  let Inst{25-21} = t;
  let Inst{20-16} = im;
  let Inst{15-13} = cc;
  let Inst{12}    = len{5};
  let Inst{11}    = p{5};
  let Inst{10}    = z;
  let Inst{9-6}   = p{4-1};
  let Inst{5}     = p{0};
  let Inst{4-0}   = len{4-0};
}

// The variable forms of extract and deposit, whose position is %sar: bit 11
// clear where the fixed forms set it, and a zero position field.  The
// doubleword forms set bit 9 and keep their length's top bit in bit 8.
let SchedRW = [WriteShift] in
class ExtractDepositSAR<bits<6> op, dag outs, dag ins, string asmstr>
    : PARISCInst<outs, ins, asmstr, []> {
  bits<3> cc;
  let Inst{31-26} = op;
  let Inst{15-13} = cc;
  let Inst{11}    = 0;
  let Uses = [SAR];
}
class ExtractSAR<bit dw>
    : ExtractDepositSAR<0b110100, (outs GPRC:$t),
                        !con((ins GPRC:$r),
                             !if(dw, (ins dclen:$len), (ins deplen:$len)),
                             !if(dw, (ins extractcond64:$cc),
                                     (ins extractcond:$cc)),
                             (ins signcompleter:$sgn)),
                        !if(dw, "extrd", "extrw") #
                            "$sgn$cc\t$r, %sar, $len, $t"> {
  bits<5> r; bits<5> t; bits<6> len; bits<1> sgn;
  let Inst{25-21} = r;
  let Inst{20-16} = t;
  let Inst{12}    = 1;
  let Inst{10}    = sgn;
  let Inst{9}     = dw;
  let Inst{8}     = !if(dw, len{5}, 0);
  let Inst{7-5}   = 0;
  let Inst{4-0}   = len{4-0};
}
class DepositSAR<bit dw, bit imm>
    : ExtractDepositSAR<0b110101, (outs GPRC:$t),
                        !con(!if(imm, (ins imm5:$r), (ins GPRC:$r)),
                             !if(dw, (ins dclen:$len), (ins deplen:$len)),
                             !if(dw, (ins extractcond64:$cc),
                                     (ins extractcond:$cc)),
                             (ins depnotz:$z)),
                        !if(dw, "depd", "depw") # !if(imm, "i", "") #
                            "$z$cc\t$r, %sar, $len, $t"> {
  bits<5> r; bits<5> t; bits<6> len; bits<1> z;
  let Inst{25-21} = t;
  let Inst{20-16} = r;
  let Inst{12}    = imm;
  let Inst{10}    = z;
  let Inst{9}     = dw;
  let Inst{8}     = !if(dw, len{5}, 0);
  let Inst{7-5}   = 0;
  let Inst{4-0}   = len{4-0};
}
def EXTRW_SAR : ExtractSAR<0>;
def EXTRD_SAR : ExtractSAR<1>;
def DEPW_SAR  : DepositSAR<0, 0>;
def DEPWI_SAR : DepositSAR<0, 1>;
def DEPD_SAR  : DepositSAR<1, 0>;
def DEPDI_SAR : DepositSAR<1, 1>;

// extru/extrs with a condition completer (assembler only): cc in bits[15:13].
// Word extract with a condition completer (raw 3-bit field at [15:13]).
let SchedRW = [WriteShift] in
class ExtractWCC<string mnem, bit sgn>
    : PARISCInst<(outs GPRC:$rd),
                 (ins GPRC:$rs, xpos:$p, deplen:$len, extractcond:$cc),
                 mnem # "$cc\t$rs, $p, $len, $rd", []> {
  bits<5> rd;
  bits<5> rs;
  bits<5> p;
  bits<5> len;
  bits<3> cc;
  let Inst{31-26} = 0b110100;   // 0x34
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{15-13} = cc;
  let Inst{12} = 1;
  let Inst{11} = 1;             // 3 << 11
  let Inst{10} = sgn;
  let Inst{9-5} = p;
  let Inst{4-0} = len;
}
let isCodeGenOnly = 1 in def EXTRU_CC : ExtractWCC<"extru", 0>;
let isCodeGenOnly = 1 in def EXTR_CC  : ExtractWCC<"extrs", 1>;

// Move and branch (assembler only): movb,cond r1,r2,target / movib,cond i,r2,t.
// opcode 0x32 (movb) / 0x33 (movib), r2[25:21], r1-or-im5[20:16], cond[15:13],
// nullify bit1, 12-bit PC-relative displacement.
// move-and-branch: opcode 0x32 (movb) / 0x33 (movib), r2[25:21], src[20:16],
// 3-bit condition [15:13], nullify bit1, PCREL12F target.
def MOVB : PARISCInst<(outs),
    (ins GPRC:$r1, GPRC:$r2, brtarget12:$target, movbcond:$cond,
     nullifyflag:$n),
    "movb$cond$n\t$r1, $r2, $target", []> {
  bits<5>  r1;
  bits<5>  r2;
  bits<13> target;
  bits<3>  cond;
  bits<1>  n;
  let Inst{31-26} = 0b110010;   // 0x32
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = cond;
  let Inst{12-2}  = target{12-2};
  let Inst{0}  = target{0};
  let Inst{1}     = n;
  let isBranch = 1;
  let isTerminator = 1;
}
def MOVIB : PARISCInst<(outs),
    (ins imm5:$im, GPRC:$r2, brtarget12:$target, movbcond:$cond,
     nullifyflag:$n),
    "movib$cond$n\t$im, $r2, $target", []> {
  bits<5>  im;
  bits<5>  r2;
  bits<13> target;
  bits<3>  cond;
  bits<1>  n;
  let Inst{31-26} = 0b110011;   // 0x33
  let Inst{25-21} = r2;
  let Inst{20-16} = im;
  let Inst{15-13} = cond;
  let Inst{12-2}  = target{12-2};
  let Inst{0}  = target{0};
  let Inst{1}     = n;
  let isBranch = 1;
  let isTerminator = 1;
}

// Branch on bit (assembler only): bb,</,>= $r, $pos, $target [,n].
// opcode 0x31, pos[25:21], reg[20:16], cond bit15 (0 for <, 1 for >=),
// fixed bit14, nullify bit1, 12-bit PC-relative displacement.  Bit 13 is the
// doubleword "*", which carries the position's high bit inverted: bb,*< r,8
// sets it, and bb,*< r,40 is the same word as bb,< r,8, as GNU as writes it.
def BB : PARISCInst<(outs),
    (ins GPRC:$r, i32imm:$pos, brtarget12:$target, bbcond:$cond,
     nullifyflag:$n),
    "bb$cond$n\t$r, $pos, $target", []> {
  bits<5>  r;
  bits<5>  pos;
  bits<13> target;
  bits<2>  cond;
  bits<1>  n;
  let Inst{31-26} = 0b110001;   // 0x31
  let Inst{25-21} = pos;
  let Inst{20-16} = r;
  let Inst{15}    = cond{0};
  let Inst{14}    = 1;
  let Inst{13}    = cond{1};
  let Inst{12-2}  = target{12-2};
  let Inst{0}  = target{0};
  let Inst{1}     = n;
  let isBranch = 1;
  let isTerminator = 1;
}

// The selected spellings of bb, with cmpib's operands: the position comes first
// and the nullify completer last.  The word form on a doubleword register tests
// the low word, whose positions are the ones it encodes; the "*" form reaches
// the high word.
let SchedRW = [WriteBranch], isCodeGenOnly = 1 in
class BBc<string cond, bit ge, bit d, RegisterClass RC>
    : PARISCInst<(outs), (ins i32imm:$pos, RC:$r, brtarget12:$dst,
                          nullifyflag:$n),
                 "bb" # cond # "$n\t$r, $pos, $dst", []> {
  bits<5>  pos;
  bits<5>  r;
  bits<13> dst;
  bits<1>  n;
  let Inst{31-26} = 0b110001;
  let Inst{25-21} = pos;
  let Inst{20-16} = r;
  let Inst{15}    = ge;
  let Inst{14}    = 1;
  let Inst{13}    = d;
  let Inst{12-2}  = dst{12-2};
  let Inst{1}     = n;
  let Inst{0}     = dst{0};
  let isBranch = 1;
  let isTerminator = 1;
}

def BBC_LT    : BBc<",<",   0, 0, GPRC>;
def BBC_GE    : BBc<",>=",  1, 0, GPRC>;
def BBC_W_LT  : BBc<",<",   0, 0, GPRC64>;
def BBC_W_GE  : BBc<",>=",  1, 0, GPRC64>;
def BBC_D_LT  : BBc<",*<",  0, 1, GPRC64>;
def BBC_D_GE  : BBc<",*>=", 1, 1, GPRC64>;

// Branch on the bit %sar names (assembler only): bb,cond $r, %sar, $target,
// PA1.x's bvb.  Opcode 0x30 with the position field zero; the rest as bb.
let SchedRW = [WriteBranch] in
def BB_SAR : PARISCInst<(outs),
    (ins GPRC:$r, brtarget12:$target, bbcond:$cond, nullifyflag:$n),
    "bb$cond$n\t$r, %sar, $target", []> {
  bits<5>  r;
  bits<13> target;
  bits<2>  cond;
  bits<1>  n;
  let Inst{31-26} = 0b110000;   // 0x30
  let Inst{25-21} = 0;
  let Inst{20-16} = r;
  let Inst{15}    = cond{0};
  let Inst{14}    = 1;
  let Inst{13}    = cond{1};
  let Inst{12-2}  = target{12-2};
  let Inst{0}  = target{0};
  let Inst{1}     = n;
  let isBranch = 1;
  let isTerminator = 1;
}

// General compare-and-branch (cmpb/comb): one record per condition, opcode
// 0x20 (true) / 0x22 (false) with the 3-bit field, PCREL12F target, nullify in
// bit1.  These share their encoding with the comb family used by codegen, so
// they are isCodeGenOnly (the parser emits them; the disassembler decodes the
// bytes through the comb records instead).
let SchedRW = [WriteBranch] in
class CMPBc<string cond, bits<6> op, bits<3> condf>
    : PARISCInst<(outs),
                 (ins GPRC:$r1, GPRC:$r2, brtarget12:$dst, nullifyflag:$n),
                 "cmpb" # !if(!empty(cond), "", "," # cond) #
                     "$n\t$r1, $r2, $dst", []> {
  bits<5>  r1;
  bits<5>  r2;
  bits<13> dst;
  bits<1>  n;
  let Inst{31-26} = op;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = condf;
  let Inst{12-2}  = dst{12-2};
  let Inst{0}  = dst{0};
  let Inst{1}     = n;
  let isBranch = 1;
  let isTerminator = 1;
  let isCodeGenOnly = 1;
}

def CMPB_EQ : CMPBc<"=", 0b100000, 1>;   // 0x20
def CMPB_LT : CMPBc<"<", 0b100000, 2>;
def CMPB_LE : CMPBc<"<=", 0b100000, 3>;
def CMPB_ULT : CMPBc<"<<", 0b100000, 4>;
def CMPB_ULE : CMPBc<"<<=", 0b100000, 5>;
def CMPB_NE : CMPBc<"<>", 0b100010, 1>;   // 0x22
def CMPB_GE : CMPBc<">=", 0b100010, 2>;
def CMPB_GT : CMPBc<">", 0b100010, 3>;
def CMPB_UGE : CMPBc<">>=", 0b100010, 4>;
def CMPB_UGT : CMPBc<">>", 0b100010, 5>;
def CMPB_NEVER : CMPBc<"", 0b100000, 0>;
def CMPB_SV : CMPBc<"sv", 0b100000, 6>;
def CMPB_OD : CMPBc<"od", 0b100000, 7>;
def CMPB_TR : CMPBc<"tr", 0b100010, 0>;
def CMPB_NSV : CMPBc<"nsv", 0b100010, 6>;
def CMPB_EV : CMPBc<"ev", 0b100010, 7>;

// Compare/add-immediate-and-branch (assembler only): opcode 0x21/0x23 (cmpib)
// or 0x29/0x2b (addib); im5 in bits[20:16], reg in bits[25:21], condition field
// in bits[15:13], nullify in bit1, PCREL12F target.  The condition selects the
// opcode's low bit (base for the first five, base+2 for the reversed five), so
// there is one record per condition, mirroring the comb family.
let SchedRW = [WriteBranch] in
class CMPADDIB<string mn, string cond, bits<6> op, bits<3> condf,
               RegisterClass RC = GPRC>
    : PARISCInst<(outs),
                 (ins imm5:$imm, RC:$r, brtarget12:$dst, nullifyflag:$n),
                 // The doubleword mnemonics end in the ",*" the condition
                 // follows directly.
                 mn # !if(!or(!empty(cond), !ne(!find(mn, "*"), -1)), "", ",") #
                     cond #
                     "$n\t$imm, $r, $dst", []> {
  bits<5>  imm;
  bits<5>  r;
  bits<13> dst;
  bits<1>  n;
  let Inst{31-26} = op;
  let Inst{25-21} = r;
  let Inst{20-16} = imm;
  let Inst{15-13} = condf;
  let Inst{12-2}  = dst{12-2};
  let Inst{0}  = dst{0};
  let Inst{1}     = n;
  let isBranch = 1;
  let isTerminator = 1;
}

def CMPIB_EQ  : CMPADDIB<"cmpib", "=",   0b100001, 1>;   // 0x21
def CMPIB_LT  : CMPADDIB<"cmpib", "<",   0b100001, 2>;
def CMPIB_LE  : CMPADDIB<"cmpib", "<=",  0b100001, 3>;
def CMPIB_ULT : CMPADDIB<"cmpib", "<<",  0b100001, 4>;
def CMPIB_ULE : CMPADDIB<"cmpib", "<<=", 0b100001, 5>;
def CMPIB_NE  : CMPADDIB<"cmpib", "<>",  0b100011, 1>;   // 0x23
def CMPIB_GE  : CMPADDIB<"cmpib", ">=",  0b100011, 2>;
def CMPIB_GT  : CMPADDIB<"cmpib", ">",   0b100011, 3>;
def CMPIB_UGE : CMPADDIB<"cmpib", ">>=", 0b100011, 4>;
def CMPIB_UGT : CMPADDIB<"cmpib", ">>",  0b100011, 5>;
def CMPIB_NEVER : CMPADDIB<"cmpib", "",    0b100001, 0>;
def CMPIB_SV    : CMPADDIB<"cmpib", "sv",  0b100001, 6>;
def CMPIB_OD    : CMPADDIB<"cmpib", "od",  0b100001, 7>;
def CMPIB_TR    : CMPADDIB<"cmpib", "tr",  0b100011, 0>;
def CMPIB_NSV   : CMPADDIB<"cmpib", "nsv", 0b100011, 6>;
def CMPIB_EV    : CMPADDIB<"cmpib", "ev",  0b100011, 7>;

// The doubleword spellings.  cmpib,* gathers into one opcode, 0x3b, with the
// condition field carrying the sense that the word form splits across two
// opcodes; addib,* keeps its opcode and sets the field's high bit.  Neither
// has a form for every word condition: <<= and >> are missing from one, the
// overflow conditions from the other.
def CMPIB_D_EQ  : CMPADDIB<"cmpib,*", "=",   0b111011, 1, GPRC64>;   // 0x3b
def CMPIB_D_LT  : CMPADDIB<"cmpib,*", "<",   0b111011, 2, GPRC64>;
def CMPIB_D_LE  : CMPADDIB<"cmpib,*", "<=",  0b111011, 3, GPRC64>;
def CMPIB_D_ULT : CMPADDIB<"cmpib,*", "<<",  0b111011, 0, GPRC64>;
def CMPIB_D_NE  : CMPADDIB<"cmpib,*", "<>",  0b111011, 5, GPRC64>;
def CMPIB_D_GE  : CMPADDIB<"cmpib,*", ">=",  0b111011, 6, GPRC64>;
def CMPIB_D_GT  : CMPADDIB<"cmpib,*", ">",   0b111011, 7, GPRC64>;
def CMPIB_D_UGE : CMPADDIB<"cmpib,*", ">>=", 0b111011, 4, GPRC64>;

// The doubleword conditions share their encodings with the overflow ones the
// word form spells differently -- addib,*<> and addib,vnz are the same
// instruction -- so these are spellings the assembler accepts rather than
// names the disassembler prints.
let isCodeGenOnly = 1 in {
def ADDIB_D_EQ  : CMPADDIB<"addib,*", "=",   0b101001, 5>;
def ADDIB_D_LT  : CMPADDIB<"addib,*", "<",   0b101001, 6>;
def ADDIB_D_LE  : CMPADDIB<"addib,*", "<=",  0b101001, 7>;
def ADDIB_D_NE  : CMPADDIB<"addib,*", "<>",  0b101011, 5>;
def ADDIB_D_GE  : CMPADDIB<"addib,*", ">=",  0b101011, 6>;
def ADDIB_D_GT  : CMPADDIB<"addib,*", ">",   0b101011, 7>;
}

def ADDIB_EQ  : CMPADDIB<"addib", "=",   0b101001, 1>;   // 0x29
def ADDIB_LT  : CMPADDIB<"addib", "<",   0b101001, 2>;
def ADDIB_LE  : CMPADDIB<"addib", "<=",  0b101001, 3>;
def ADDIB_NUV : CMPADDIB<"addib", "nuv", 0b101001, 4>;
def ADDIB_ZNV : CMPADDIB<"addib", "znv", 0b101001, 5>;
def ADDIB_NE  : CMPADDIB<"addib", "<>",  0b101011, 1>;   // 0x2b
def ADDIB_GE  : CMPADDIB<"addib", ">=",  0b101011, 2>;
def ADDIB_GT  : CMPADDIB<"addib", ">",   0b101011, 3>;
def ADDIB_UV  : CMPADDIB<"addib", "uv",  0b101011, 4>;
def ADDIB_VNZ : CMPADDIB<"addib", "vnz", 0b101011, 5>;
// The wide ABI spells fields 5 to 7 as the doubleword conditions; the printer
// swaps these for the ADDIB_D records there.
def ADDIB_NEVER : CMPADDIB<"addib", "",    0b101001, 0>;
def ADDIB_SV    : CMPADDIB<"addib", "sv",  0b101001, 6>;
def ADDIB_OD    : CMPADDIB<"addib", "od",  0b101001, 7>;
def ADDIB_TR    : CMPADDIB<"addib", "tr",  0b101011, 0>;
def ADDIB_NSV   : CMPADDIB<"addib", "nsv", 0b101011, 6>;
def ADDIB_EV    : CMPADDIB<"addib", "ev",  0b101011, 7>;

// Add-and-branch: addb r1, r2, target adds r1 into r2 and branches on the
// add's condition.  Opcode 0x28 carries the first eight conditions and 0x2a
// their reverses, with the field in bits[15:13]; r1 is in the r-field and r2
// in the b-field, where GNU as puts them.  Like addib, the word form's
// overflow and parity fields are the doubleword conditions in PA 2.0.
let SchedRW = [WriteBranch] in
class ADDBc<string mn, string cond, bits<6> op, bits<3> condf>
    : PARISCInst<(outs),
                 (ins GPRC:$r1, GPRC:$r2, brtarget12:$dst, nullifyflag:$n),
                 mn # !if(!or(!empty(cond), !ne(!find(mn, "*"), -1)), "", ",") #
                     cond #
                     "$n\t$r1, $r2, $dst", []> {
  bits<5>  r1;
  bits<5>  r2;
  bits<13> dst;
  bits<1>  n;
  let Inst{31-26} = op;
  let Inst{25-21} = r2;
  let Inst{20-16} = r1;
  let Inst{15-13} = condf;
  let Inst{12-2}  = dst{12-2};
  let Inst{0}  = dst{0};
  let Inst{1}     = n;
  let isBranch = 1;
  let isTerminator = 1;
}

let isCodeGenOnly = 1 in {
def ADDB_D_EQ  : ADDBc<"addb,*", "=",   0b101000, 5>;
def ADDB_D_LT  : ADDBc<"addb,*", "<",   0b101000, 6>;
def ADDB_D_LE  : ADDBc<"addb,*", "<=",  0b101000, 7>;
def ADDB_D_NE  : ADDBc<"addb,*", "<>",  0b101010, 5>;
def ADDB_D_GE  : ADDBc<"addb,*", ">=",  0b101010, 6>;
def ADDB_D_GT  : ADDBc<"addb,*", ">",   0b101010, 7>;
}

def ADDB_EQ    : ADDBc<"addb", "=",   0b101000, 1>;   // 0x28
def ADDB_LT    : ADDBc<"addb", "<",   0b101000, 2>;
def ADDB_LE    : ADDBc<"addb", "<=",  0b101000, 3>;
def ADDB_NUV   : ADDBc<"addb", "nuv", 0b101000, 4>;
def ADDB_ZNV   : ADDBc<"addb", "znv", 0b101000, 5>;
def ADDB_NE    : ADDBc<"addb", "<>",  0b101010, 1>;   // 0x2a
def ADDB_GE    : ADDBc<"addb", ">=",  0b101010, 2>;
def ADDB_GT    : ADDBc<"addb", ">",   0b101010, 3>;
def ADDB_UV    : ADDBc<"addb", "uv",  0b101010, 4>;
def ADDB_VNZ   : ADDBc<"addb", "vnz", 0b101010, 5>;
def ADDB_NEVER : ADDBc<"addb", "",    0b101000, 0>;
def ADDB_SV    : ADDBc<"addb", "sv",  0b101000, 6>;
def ADDB_OD    : ADDBc<"addb", "od",  0b101000, 7>;
def ADDB_TR    : ADDBc<"addb", "tr",  0b101010, 0>;
def ADDB_NSV   : ADDBc<"addb", "nsv", 0b101010, 6>;
def ADDB_EV    : ADDBc<"addb", "ev",  0b101010, 7>;

// add immediate: addi imm11, rs, rd (assembler only).
let Defs = [CARRY] in
def ADDI : PARISCInst<(outs GPRC:$rd), (ins imm11:$imm, GPRC:$rs),
    "addi\t$imm,$rs,$rd", []> {
  let hasSideEffects = 0;
  bits<5>  rd;
  bits<11> imm;
  bits<5>  rs;
  let Inst{31-26} = 0b101101;   // 0x2d
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{15-11} = 0;          // no condition, no trap: those are ADDI_CC's
  let Inst{10-0}  = imm;
}

// Load and clear word (atomic) -- the kernel's spinlock primitive.
// ldcw[,co] d(b),t -- opcode 0x03 short form (bit12=1), ext 0x07 in [8:6];
// the ,co (coherent) variant sets bit10.  Parser routes plain "ldcw" through
// LOAD_SHORT, so these records exist mainly for disassembly.
let SchedRW = [WriteLoad] in
class LoadClearWord<bit co, string asm>
    : PARISCInst<(outs GPRC:$t), (ins GPRC:$b, imm5:$off),
                 asm # "\t$off($b), $t", []> {
  bits<5> t; bits<5> b; bits<5> off;
  let Inst{31-26} = 0b000011;
  let Inst{25-21} = b;
  let Inst{20-16} = off;
  let Inst{12}    = 1;
  let Inst{10}    = co;
  let Inst{8-6}   = 0b111;   // ext 0x07
  let Inst{13}    = 0; let Inst{9} = 0; let Inst{5} = 0;
  let Inst{4-0}   = t;
}
def LDCW    : LoadClearWord<0, "ldcw">;
def LDCW_CO : LoadClearWord<1, "ldcw,co">;

// A fence, as gcc makes one: ldcw of the doubleword-aligned word just above
// the stack pointer, which orders every access before it against every one
// after.  %r1 holds the address and receives the word.
let isCodeGenOnly = 1, isPseudo = 1, hasSideEffects = 1, mayLoad = 1,
    mayStore = 1, Defs = [R1], Uses = [R30] in
def PARISC_FENCE : PARISCInst<(outs), (ins), "", []>;

// A word store to any address; see the AsmPrinter.  ISel adds $tmp, which
// holds the rotated value.
let isCodeGenOnly = 1, isPseudo = 1, hasSideEffects = 0, mayStore = 1,
    Defs = [SAR], Constraints = "@earlyclobber $tmp",
    SchedRW = [WriteStore] in
def PARISC_STORE_UNALIGNED : PARISCInst<(outs GPRC:$tmp),
                                        (ins GPRC:$val, GPRC:$ptr), "", []>;

// Word load/store with base modify (,ma = post, ,mb = pre) -- 0x03 short form.
def LDW_MA : LoadWordShortM<0, "ldw,ma">;
def LDW_MB : LoadWordShortM<1, "ldw,mb">;
def STW_MA : StoreWordShortM<0, "stw,ma">;
def STW_MB : StoreWordShortM<1, "stw,mb">;

// The byte and halfword base-modify forms share the encoding, differing only
// in the size field.
// The wide ABI's doubleword shares the same encoding, size three.
def LDD_MA : LoadShortM<0b11, 0, "ldd,ma">;
def LDD_MB : LoadShortM<0b11, 1, "ldd,mb">;
def STD_MA : StoreShortM<0b11, 0, "std,ma">;
def STD_MB : StoreShortM<0b11, 1, "std,mb">;

def LDB_MA : LoadShortM<0b00, 0, "ldb,ma">;
def LDB_MB : LoadShortM<0b00, 1, "ldb,mb">;
def LDH_MA : LoadShortM<0b01, 0, "ldh,ma">;
def LDH_MB : LoadShortM<0b01, 1, "ldh,mb">;
def STB_MA : StoreShortM<0b00, 0, "stb,ma">;
def STB_MB : StoreShortM<0b00, 1, "stb,mb">;
def STH_MA : StoreShortM<0b01, 0, "sth,ma">;
def STH_MB : StoreShortM<0b01, 1, "sth,mb">;

// As the FP forms, those code generation uses, with the write of the base.
class LoadShortWB<bits<2> size, bit pre, string mnem>
    : LoadShortM<size, pre, mnem, (outs GPRC:$wb, GPRC:$t)>;
class StoreShortWB<bits<2> size, bit pre, string mnem>
    : StoreShortM<size, pre, mnem, (outs GPRC:$wb)>;
let isCodeGenOnly = 1, hasSideEffects = 0, Constraints = "$b = $wb" in {
let SchedRW = [WriteBaseMod, WriteLoad] in {
def LDB_MA_WB : LoadShortWB<0b00, 0, "ldb,ma">;
def LDB_MB_WB : LoadShortWB<0b00, 1, "ldb,mb">;
def LDH_MA_WB : LoadShortWB<0b01, 0, "ldh,ma">;
def LDH_MB_WB : LoadShortWB<0b01, 1, "ldh,mb">;
def LDW_MA_WB : LoadShortWB<0b10, 0, "ldw,ma">;
def LDW_MB_WB : LoadShortWB<0b10, 1, "ldw,mb">;
}
let SchedRW = [WriteBaseMod, WriteStore] in {
def STB_MA_WB : StoreShortWB<0b00, 0, "stb,ma">;
def STB_MB_WB : StoreShortWB<0b00, 1, "stb,mb">;
def STH_MA_WB : StoreShortWB<0b01, 0, "sth,ma">;
def STH_MB_WB : StoreShortWB<0b01, 1, "sth,mb">;
def STW_MA_WB : StoreShortWB<0b10, 0, "stw,ma">;
def STW_MB_WB : StoreShortWB<0b10, 1, "stw,mb">;
}
}

// Assembler-only system/privileged instructions.
def SYNC  : PARISCInst<(outs), (ins), "sync", []> { let Inst = 0x00000400; }
// Power management: disable and enable, both fixed encodings.  The kernel
// brackets its idle loop with them.
def PMDIS : PARISCInst<(outs), (ins), "pmdis", []> { let Inst = 0x30000280; }
def PMENB : PARISCInst<(outs), (ins), "pmenb", []> { let Inst = 0x30000680; }
let SchedRW = [WriteALU] in {
// pmdis,n: disable power management without nullifying.  (GNU as's
// spelling; the bit is the coprocessor operations' ,n.)
def PMDIS_N : PARISCInst<(outs), (ins), "pmdis,n", []> {
  let Inst = 0x300002a0;
}
// fid: the floating-point unit's identify, coprocessor zero's zero word.
def FID : PARISCInst<(outs), (ins), "fid", []> { let Inst = 0x30000000; }
}
def BREAK : PARISCInst<(outs), (ins i32imm:$i5, i32imm:$i13),
    "break\t$i5,$i13", []> {
  bits<5>  i5;
  bits<13> i13;
  let Inst{31-26} = 0b000000;
  let Inst{25-13} = i13;
  let Inst{12-5}  = 0b00000000;
  let Inst{4-0}   = i5;
}
// The special function unit operations, opcode 0x04: the unit in bits 8-6,
// the form in bits 10-9, and an operation the unit defines, split around the
// registers each form names.
class SpecialOp<bits<2> form, dag outs, dag ins, string asm>
    : PARISCInst<outs, ins, asm, []> {
  bits<3> sfu;
  bits<1> n;
  let Inst{31-26} = 0b000100;
  let Inst{10-9}  = form;
  let Inst{8-6}   = sfu;
  let Inst{5}     = n;
}
let SchedRW = [WriteALU], hasSideEffects = 1 in {
def SPOP0 : SpecialOp<0, (outs), (ins i32imm:$sfu, i32imm:$sop, nullifyflag:$n),
                      "spop0,$sfu,$sop$n"> {
  bits<20> sop;
  let Inst{25-11} = sop{19-5};
  let Inst{4-0}   = sop{4-0};
}
def SPOP1 : SpecialOp<1, (outs GPRC:$t),
                      (ins i32imm:$sfu, i32imm:$sop, nullifyflag:$n),
                      "spop1,$sfu,$sop$n\t$t"> {
  bits<5> t;
  bits<15> sop;
  let Inst{25-11} = sop;
  let Inst{4-0}   = t;
}
def SPOP2 : SpecialOp<2, (outs),
                      (ins GPRC:$b, i32imm:$sfu, i32imm:$sop, nullifyflag:$n),
                      "spop2,$sfu,$sop$n\t$b"> {
  bits<5> b;
  bits<15> sop;
  let Inst{25-21} = b;
  let Inst{20-11} = sop{14-5};
  let Inst{4-0}   = sop{4-0};
}
def SPOP3 : SpecialOp<3, (outs),
                      (ins GPRC:$x, GPRC:$b, i32imm:$sfu, i32imm:$sop,
                           nullifyflag:$n),
                      "spop3,$sfu,$sop$n\t$x, $b"> {
  bits<5> x;
  bits<5> b;
  bits<10> sop;
  let Inst{25-21} = b;
  let Inst{20-16} = x;
  let Inst{15-11} = sop{9-5};
  let Inst{4-0}   = sop{4-0};
}
// copr: a coprocessor operation, opcode 0x0c.  Units 0 and 1 are the FP
// coprocessor's, whose records decode them; the disassembler decodes the
// other units' words as this.
let isCodeGenOnly = 1 in
def COPR : PARISCInst<(outs), (ins i32imm:$uid, i32imm:$sop, nullifyflag:$n),
                      "copr,$uid,$sop$n", []> {
  bits<3> uid;
  bits<22> sop;
  bits<1> n;
  let Inst{31-26} = 0b001100;
  let Inst{25-9}  = sop{21-5};
  let Inst{8-6}   = uid;
  let Inst{5}     = n;
  let Inst{4-0}   = sop{4-0};
}
}
// diag: the implementation-dependent diagnose operation, opcode 0x05 with its
// other 26 bits for the processor to interpret.
let SchedRW = [WriteALU], hasSideEffects = 1 in
def DIAG : PARISCInst<(outs), (ins i32imm:$i26), "diag\t$i26", []> {
  bits<26> i26;
  let Inst{31-26} = 0b000101;
  let Inst{25-0}  = i26;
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
let isCommutable = 1 in
def ADDL   : ALUrrNbare<"add,l",  0x28>;
def UADDCM : ALUrrNbare<"uaddcm", 0x26>;

// A plain add leaves the carry alone.  add,l does as well as add unless it is
// nullified, where it costs 1 cycle to add's 3 on the PA-8900.
def : Pat<(add i32:$r1, i32:$r2), (ADDL GPRC:$r1, GPRC:$r2)>;

// andcm and uaddcm complement their b operand: x & ~y is andcm x,y and ~x is
// uaddcm %r0,x, as gcc emits them, where ~x would otherwise be an ldo -1 and
// an xor.
def : Pat<(and i32:$a, (not i32:$b)), (ANDCM GPRC:$a, GPRC:$b)>;
def : Pat<(not i32:$a), (UADDCM R0, GPRC:$a)>;
def : Pat<(and i64:$a, (not i64:$b)), (ANDCM64 GPRC64:$a, GPRC64:$b)>;
def : Pat<(not i64:$a), (UADDCM64 (i64 R0), GPRC64:$a)>;

// dcor[,i] r, t -- decimal correct after a BCD add: opcode 0x02, r[25:21],
// zero [20:16], unit condition [15:12], sub-op 0x2e (0x2f for the intermediate
// form ,i) [11:6], d[5], t[4:0].  Assembler only.
class DCORForm<bits<6> subop, string n>
    : PARISCInst<(outs GPRC:$t), (ins GPRC:$r, condimm:$cond),
                 n # "$cond\t$r, $t", []> {
  bits<5> t;
  bits<5> r;
  bits<16> cond;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = r;
  let Inst{20-16} = 0;
  let Inst{15-12} = cond{15-12};
  let Inst{11-6}  = subop;
  let Inst{5}     = cond{4};
  let Inst{4-0}   = t;
}
let SchedRW = [WriteALU] in {
def DCOR   : DCORForm<0x2e, "dcor">;
def DCOR_I : DCORForm<0x2f, "dcor,i">;
}

// PA 2.0's halfword (multimedia) operations on the four 16-bit parts of a
// register.  Assembler and disassembler only.  Opcode 0x02 carries the
// arithmetic: x[20:16], b[25:21], a fixed sub-op in [15:8] and [5], and
// [7:6] either the saturation (hadd/hsub: 3 modulo, 1 ,ss, 0 ,us) or the
// shift amount (hshladd/hshradd).  Opcode 0x3e carries the rest.
class HalfOp<bits<8> subop, bits<2> low, string n>
    : PARISCInst<(outs GPRC:$t), (ins GPRC:$x, GPRC:$b), n # "\t$x, $b, $t",
                 []> {
  bits<5> t; bits<5> x; bits<5> b;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = b; let Inst{20-16} = x;
  let Inst{15-8} = subop; let Inst{7-6} = low; let Inst{5} = 0;
  let Inst{4-0} = t;
}
class HalfShAddOp<bits<8> subop, string n>
    : PARISCInst<(outs GPRC:$t), (ins GPRC:$x, i32imm:$sa, GPRC:$b),
                 n # "\t$x, $sa, $b, $t", []> {
  bits<5> t; bits<5> x; bits<5> b; bits<2> sa;
  let Inst{31-26} = 0b000010;
  let Inst{25-21} = b; let Inst{20-16} = x;
  let Inst{15-8} = subop; let Inst{7-6} = sa; let Inst{5} = 0;
  let Inst{4-0} = t;
}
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
// mixh/mixw,l|r x, b, t: bit 10 set for mixh, bit 14 set for ,r.
class MixOp<bit half, bit right, string n>
    : PARISCInst<(outs GPRC:$t), (ins GPRC:$x, GPRC:$b), n # "\t$x, $b, $t",
                 []> {
  bits<5> t; bits<5> x; bits<5> b;
  let Inst{31-26} = 0b111110;
  let Inst{25-21} = b; let Inst{20-16} = x;
  let Inst{15} = 1; let Inst{14} = right; let Inst{13} = 0;
  let Inst{12-11} = 0; let Inst{10} = half; let Inst{9-5} = 0;
  let Inst{4-0} = t;
}
def permhsel : Operand<i32> {
  let PrintMethod = "printPermhSel";
}
// permh,c0c1c2c3 r, t: r in both [25:21] and [20:16], and the four 2-bit
// halfword selectors at [14:13], [11:10], [9:8] and [7:6].
class PermhOp<RegisterClass RC>
    : PARISCInst<(outs RC:$t), (ins RC:$r, permhsel:$sel),
                 "permh,$sel\t$r, $t", []> {
  bits<5> t; bits<5> r; bits<8> sel;
  let Inst{31-26} = 0b111110;
  let Inst{25-21} = r; let Inst{20-16} = r;
  let Inst{15} = 0; let Inst{14-13} = sel{7-6}; let Inst{12} = 0;
  let Inst{11-6} = sel{5-0}; let Inst{5} = 0;
  let Inst{4-0} = t;
  let SchedRW = [WriteShift];
  let DecoderMethod = "decodePermh";
}
def PERMH : PermhOp<GPRC>;
// Codegen-only doubleword forms, for a doubleword bswap on the wide target.
let isCodeGenOnly = 1 in def PERMH64 : PermhOp<GPRC64>;
let SchedRW = [WriteALU] in {
def HADD    : HalfOp<0x03, 0b11, "hadd">;
def HADD_SS : HalfOp<0x03, 0b01, "hadd,ss">;
def HADD_US : HalfOp<0x03, 0b00, "hadd,us">;
def HSUB    : HalfOp<0x01, 0b11, "hsub">;
def HSUB_SS : HalfOp<0x01, 0b01, "hsub,ss">;
def HSUB_US : HalfOp<0x01, 0b00, "hsub,us">;
def HAVG    : HalfOp<0x02, 0b11, "havg">;
def HSHLADD : HalfShAddOp<0x07, "hshladd">;
def HSHRADD : HalfShAddOp<0x05, "hshradd">;
}
let SchedRW = [WriteShift] in {
def HSHL   : HalfShiftOp<0, 0, "hshl">;
def HSHR   : HalfShiftOp<1, 1, "hshr,s">;
def HSHR_U : HalfShiftOp<1, 0, "hshr,u">;
let isCodeGenOnly = 1 in {
def HSHL64   : HalfShiftOp<0, 0, "hshl", GPRC64>;
def HSHR_U64 : HalfShiftOp<1, 0, "hshr,u", GPRC64>;
}
def MIXH_L : MixOp<1, 0, "mixh,l">;
def MIXH_R : MixOp<1, 1, "mixh,r">;
def MIXW_L : MixOp<0, 0, "mixw,l">;
def MIXW_R : MixOp<0, 1, "mixw,r">;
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

// Arithmetic add-immediate patterns.  ldo does the same addition as add,l
// without needing the constant in a register first, and unlike add it leaves
// the carry bit alone.  The immediate is an ImmLeaf, which GlobalISel imports.
def : Pat<(add i32:$rb, simm14:$imm), (LDO GPRC:$rb, simm14:$imm)>;
def : Pat<(add i64:$rb, simm14_64:$imm), (LDO64 GPRC64:$rb, simm14_64:$imm)>;

// A shift left by one to three feeding an add is one sh1add..sh3add.  The ,l
// form leaves the carry bit alone, as add,l and ldo do.
foreach sa = [1, 2, 3] in {
  def : Pat<(add (shl i32:$r1, (i32 sa)), i32:$r2),
            (SHLADD_L GPRC:$r1, sa, GPRC:$r2, 0)>;
  def : Pat<(add (shl i32:$r1, (i64 sa)), i32:$r2),
            (SHLADD_L GPRC:$r1, sa, GPRC:$r2, 0)>;
  def : Pat<(add (shl i64:$r1, (i64 sa)), i64:$r2),
            (SHLADD_L64 GPRC64:$r1, sa, GPRC64:$r2, 0)>;
}

// Global address / external-symbol materialisation: ldil L%sym, r1 ; ldo R%sym(r1), rd
def : Pat<(PARISCHi tglobaladdr:$addr),   (LDIL tglobaladdr:$addr)>;
def : Pat<(PARISCLo GPRC:$hi, tglobaladdr:$addr), (LDO GPRC:$hi, tglobaladdr:$addr)>;
def : Pat<(PARISCHi texternalsym:$addr),  (LDIL texternalsym:$addr)>;
def : Pat<(PARISCLo GPRC:$hi, texternalsym:$addr), (LDO GPRC:$hi, texternalsym:$addr)>;
def : Pat<(PARISCHi tjumptable:$addr),   (LDIL tjumptable:$addr)>;
def : Pat<(PARISCLo GPRC:$hi, tjumptable:$addr), (LDO GPRC:$hi, tjumptable:$addr)>;
def : Pat<(PARISCHi tblockaddress:$addr),   (LDIL tblockaddress:$addr)>;
def : Pat<(PARISCLo GPRC:$hi, tblockaddress:$addr), (LDO GPRC:$hi, tblockaddress:$addr)>;
def : Pat<(PARISCHi tconstpool:$addr),   (LDIL tconstpool:$addr)>;
def : Pat<(PARISCLo GPRC:$hi, tconstpool:$addr), (LDO GPRC:$hi, tconstpool:$addr)>;
// Position-independent code takes the same local addresses from the linkage
// table.
def : Pat<(PARISCgotaddr tjumptable:$addr), (LOAD_DATA_GOT tjumptable:$addr)>;
def : Pat<(PARISCgotaddr tblockaddress:$addr),
          (LOAD_DATA_GOT tblockaddress:$addr)>;
def : Pat<(PARISCgotaddr tconstpool:$addr), (LOAD_DATA_GOT tconstpool:$addr)>;

// Large integer constant materialisation (also via PARISCISD::HI/LO).
def : Pat<(PARISCHi timm:$imm),            (LDIL timm:$imm)>;
def : Pat<(PARISCLo GPRC:$hi, timm:$imm),  (LDO GPRC:$hi, timm:$imm)>;

//===----------------------------------------------------------------------===//
// Memory: word loads and stores
//===----------------------------------------------------------------------===//

// Long-displacement load: opcode | base[25:21] | rd[20:16] | disp14[13:0].
// The 14-bit displacement (or its DIR14R / DLTIND14R relocation) is encoded by
// simm14's getDisp14OpValue.
let SchedRW = [WriteLoad] in
class LoadDisp14<bits<6> op, string mnem>
    : PARISCInst<(outs GPRC:$rd), (ins GPRC:$base, disp16:$off),
                 mnem # "\t$off($base), $rd", []> {
  bits<5>  rd;
  bits<5>  base;
  bits<16> off;
  let Inst{31-26} = op;
  let Inst{25-21} = base;
  let Inst{20-16} = rd;
  let Inst{15-0}  = off;
  let mayLoad = 1;
}

// Long-displacement store: opcode | base[25:21] | rs[20:16] | disp14[13:0].
let SchedRW = [WriteStore] in
class StoreDisp14<bits<6> op, string mnem>
    : PARISCInst<(outs), (ins GPRC:$rs, GPRC:$base, disp16:$off),
                 mnem # "\t$rs, $off($base)", []> {
  bits<5>  rs;
  bits<5>  base;
  bits<16> off;
  let Inst{31-26} = op;
  let Inst{25-21} = base;
  let Inst{20-16} = rs;
  let Inst{15-0}  = off;
  let mayStore = 1;
}

// The same with a space register, off(sr,base), which only narrow mode can
// tell apart from a displacement; the disassembler decodes it by hand.
let SchedRW = [WriteLoad], isCodeGenOnly = 1 in
class LoadDisp14SR<bits<6> op, string mnem, RegisterClass RC, Operand Off>
    : PARISCInst<(outs RC:$rd), (ins spacesel2:$s, RC:$base, Off:$off),
                 mnem # "\t$off($s$base), $rd", []> {
  bits<5>  rd;
  bits<2>  s;
  bits<5>  base;
  bits<14> off;
  let Inst{31-26} = op;
  let Inst{25-21} = base;
  let Inst{20-16} = rd;
  let Inst{15-14} = s;
  let Inst{13-0}  = off;
  let mayLoad = 1;
}
let SchedRW = [WriteStore], isCodeGenOnly = 1 in
class StoreDisp14SR<bits<6> op, string mnem, RegisterClass RC, Operand Off>
    : PARISCInst<(outs), (ins RC:$rs, spacesel2:$s, RC:$base, Off:$off),
                 mnem # "\t$rs, $off($s$base)", []> {
  bits<5>  rs;
  bits<2>  s;
  bits<5>  base;
  bits<14> off;
  let Inst{31-26} = op;
  let Inst{25-21} = base;
  let Inst{20-16} = rs;
  let Inst{15-14} = s;
  let Inst{13-0}  = off;
  let mayStore = 1;
}
def LDB_SR : LoadDisp14SR<0b010000, "ldb", GPRC, simm14>;
def LDWM_SR : LoadDisp14SR<0b010011, "ldwm", GPRC, simm14>;
def STWM_SR : StoreDisp14SR<0b011011, "stwm", GPRC, simm14>;
let Inst{2} = 1, Inst{1} = 0 in {
def LDW_M20_SR : LoadDisp14SR<0b010111, "ldw${off:m}", GPRC, simm14_wm>;
def STW_M20_SR : StoreDisp14SR<0b011111, "stw${off:m}", GPRC, simm14_wm>;
}
def LDH_SR : LoadDisp14SR<0b010001, "ldh", GPRC, simm14>;
def LDW_SR : LoadDisp14SR<0b010010, "ldw", GPRC, simm14>;
def STB_SR : StoreDisp14SR<0b011000, "stb", GPRC, simm14>;
def STH_SR : StoreDisp14SR<0b011001, "sth", GPRC, simm14>;
def STW_SR : StoreDisp14SR<0b011010, "stw", GPRC, simm14>;
def LDD_SR : LoadDisp14SR<0b010100, "ldd", GPRC64, simm14_64_d> {
  let Inst{3} = 0; let Inst{2} = ?; let Inst{1} = 0;
}
def STD_SR : StoreDisp14SR<0b011100, "std", GPRC64, simm14_64_d> {
  let Inst{3} = 0; let Inst{2} = ?; let Inst{1} = 0;
}
// ldd,ma/mb and std,ma/mb, whose long records are in wide mode's layout.
let Inst{3} = 1, Inst{1} = 0 in {
let Inst{2} = 0 in {
def LDD_MA_SR : LoadDisp14SR<0b010100, "ldd,ma", GPRC, simm14_d>;
def STD_MA_SR : StoreDisp14SR<0b011100, "std,ma", GPRC, simm14_d>;
}
let Inst{2} = 1 in {
def LDD_MB_SR : LoadDisp14SR<0b010100, "ldd,mb", GPRC, simm14_d>;
def STD_MB_SR : StoreDisp14SR<0b011100, "std,mb", GPRC, simm14_d>;
}
}

def LDW : LoadDisp14<0b010010, "ldw">;    // 0x12
def STW : StoreDisp14<0b011010, "stw">;   // 0x1a

// The spill and reload of a GR64 pair, which expandPostRAPseudo splits into a
// word access per half, the high word first.
let isCodeGenOnly = 1, isPseudo = 1, hasSideEffects = 0, Size = 8 in {
let mayStore = 1 in
def STW_PAIR : PARISCInst<(outs), (ins GR64:$rs, GPRC:$base, disp16:$off),
                          "", []>;
let mayLoad = 1 in
def LDW_PAIR : PARISCInst<(outs GR64:$rd), (ins GPRC:$base, disp16:$off),
                          "", []>;
}

def : Pat<(i32 (load (addr14 GPRC:$base, simm14:$off))),
          (LDW GPRC:$base, simm14:$off)>;
def : Pat<(i32 (load i32:$addr)),
          (LDW GPRC:$addr, 0)>;

// PA 2.0 reads a load to %r0 as a prefetch, which never traps.  The memory
// operands are what keep it from being a barrier to other accesses.  A PA-8900
// gains the same from ldw and from ldd, the write prefetch, on both a read and
// a fill, and ldw has the wider displacement, so both go to ldw.
let SchedRW = [WriteLoad], isCodeGenOnly = 1, mayLoad = 1, mayStore = 1,
    hasSideEffects = 0, Predicates = [NotWide, HasPA20Insns] in
def PREFETCH : PARISCInst<(outs), (ins GPRC:$base, disp16:$off),
                          "ldw\t$off($base), %r0", []> {
  bits<5>  base;
  bits<16> off;
  let Inst{31-26} = 0b010010;
  let Inst{25-21} = base;
  let Inst{20-16} = 0;
  let Inst{15-0}  = off;
}

let Predicates = [NotWide, HasPA20Insns] in {
def : Pat<(prefetch (addr14 GPRC:$base, simm14:$off), timm, timm, (i32 1)),
          (PREFETCH GPRC:$base, simm14:$off)>;
def : Pat<(prefetch i32:$addr, timm, timm, (i32 1)),
          (PREFETCH GPRC:$addr, 0)>;
}

// The stored value is named by its register class, not its type: GlobalISel
// sees i32 and f32 alike as s32, and only a class makes the imported pattern
// check which register bank the value is in.  Without it a float in a
// floating-point register matched stw.
def : Pat<(store GPRC:$rs, (addr14 GPRC:$base, simm14:$off)),
          (STW GPRC:$rs, GPRC:$base, simm14:$off)>;
def : Pat<(store GPRC:$rs, i32:$addr),
          (STW GPRC:$rs, GPRC:$addr, 0)>;

//===----------------------------------------------------------------------===//
// Wide-mode (hppa64) 64-bit load/store: ldd/std, long-displacement form.
// The 14-bit displacement uses the same low_sign_unext encoding as ldw/stw
// (getDisp14OpValue), so simm14 is reused; only the opcode and 64-bit operands
// differ.  The effective address must be doubleword-aligned at run time.
//===----------------------------------------------------------------------===//
def LDD : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$base, disp16_64_d:$off),
                     "ldd\t$off($base), $rd", []> {
  bits<5>  rd;
  bits<5>  base;
  bits<16> off;
  let Inst{31-26} = 0b010100;   // 0x14
  let Inst{25-21} = base;
  let Inst{20-16} = rd;
  let Inst{15-0}  = off;
  let Inst{3}     = 0;          // no base modify, as against ldd,ma
  let Inst{2}     = ?;          // ,mb without ,ma's bit 3; GNU as ignores it
  let Inst{1}     = 0;          // 1 is fldd/fstd
  let mayLoad = 1;
}

def STD : PARISCInst<(outs), (ins GPRC64:$rs, GPRC64:$base, disp16_64_d:$off),
                     "std\t$rs, $off($base)", []> {
  bits<5>  rs;
  bits<5>  base;
  bits<16> off;
  let Inst{31-26} = 0b011100;   // 0x1c
  let Inst{25-21} = base;
  let Inst{20-16} = rs;
  let Inst{15-0}  = off;
  let Inst{3}     = 0;          // no base modify, as against std,ma
  let Inst{2}     = ?;          // ,mb without ,ma's bit 3; GNU as ignores it
  let Inst{1}     = 0;          // 1 is fldd/fstd
  let mayStore = 1;
}

// i64 load/store, with a constant offset folded into the displacement where it
// fits.  Everything the wide ABI addresses off the argument pointer or the
// stack pointer is at a constant offset, so this is most of them.
def : Pat<(i64 (load (addr14d_64 GPRC64:$base, simm14_64_d:$off))),
          (LDD GPRC64:$base, simm14_64_d:$off)>;
def : Pat<(i64 (load i64:$addr)),
          (LDD GPRC64:$addr, 0)>;
def : Pat<(store GPRC64:$rs, (addr14d_64 GPRC64:$base, simm14_64_d:$off)),
          (STD GPRC64:$rs, GPRC64:$base, simm14_64_d:$off)>;
def : Pat<(store GPRC64:$rs, i64:$addr),
          (STD GPRC64:$rs, GPRC64:$addr, 0)>;

//===----------------------------------------------------------------------===//
// Memory: halfword and byte loads/stores
//===----------------------------------------------------------------------===//

// ldb/ldh zero-extend on PA-RISC; sign-extension requires a follow-up extrs.
def LDH : LoadDisp14<0b010001, "ldh">;    // 0x11
def LDB : LoadDisp14<0b010000, "ldb">;    // 0x10
def STH : StoreDisp14<0b011001, "sth">;   // 0x19
def STB : StoreDisp14<0b011000, "stb">;   // 0x18

// Zero-extending and any-extending loads (ldb/ldh zero-extend natively).
def : Pat<(i32 (zextloadi8  (addr14 GPRC:$base, simm14:$off))),
          (LDB GPRC:$base, simm14:$off)>;
def : Pat<(i32 (zextloadi8  i32:$addr)), (LDB GPRC:$addr, 0)>;
def : Pat<(i32 (extloadi8   (addr14 GPRC:$base, simm14:$off))),
          (LDB GPRC:$base, simm14:$off)>;
def : Pat<(i32 (extloadi8   i32:$addr)), (LDB GPRC:$addr, 0)>;
def : Pat<(i32 (zextloadi16 (addr14 GPRC:$base, simm14:$off))),
          (LDH GPRC:$base, simm14:$off)>;
def : Pat<(i32 (zextloadi16 i32:$addr)), (LDH GPRC:$addr, 0)>;
def : Pat<(i32 (extloadi16  (addr14 GPRC:$base, simm14:$off))),
          (LDH GPRC:$base, simm14:$off)>;
def : Pat<(i32 (extloadi16  i32:$addr)), (LDH GPRC:$addr, 0)>;

// Sign-extending loads: ldb/ldh zero-extend; EXTR (extrs) adds sign
// extension.  These patterns must appear AFTER the EXTR definition below.

// Truncating store patterns.
def : Pat<(truncstorei16 i32:$rs, (addr14 GPRC:$base, simm14:$off)),
          (STH GPRC:$rs, GPRC:$base, simm14:$off)>;
def : Pat<(truncstorei16 i32:$rs, i32:$addr),
          (STH GPRC:$rs, GPRC:$addr, 0)>;
def : Pat<(truncstorei8  i32:$rs, (addr14 GPRC:$base, simm14:$off)),
          (STB GPRC:$rs, GPRC:$base, simm14:$off)>;
def : Pat<(truncstorei8  i32:$rs, i32:$addr),
          (STB GPRC:$rs, GPRC:$addr, 0)>;

//===----------------------------------------------------------------------===//
// Wide-mode (hppa64) sub-word load/store into 64-bit registers.  Same encodings
// as ldb/ldh/stb/sth/ldw, GPRC64 operands; ldb/ldh/ldw zero-extend into the full
// 64-bit register.  Zero-offset only (frame offsets set at MI level).
//===----------------------------------------------------------------------===//
let SchedRW = [WriteLoad] in
class LoadDisp14_64<bits<6> op, string mnem>
    : PARISCInst<(outs GPRC64:$rd), (ins GPRC64:$base, simm14_64:$off),
                 mnem # "\t$off($base), $rd", []> {
  bits<5> rd; bits<5> base; bits<14> off;
  let Inst{31-26} = op; let Inst{25-21} = base; let Inst{20-16} = rd;
  let Inst{13-0} = off; let mayLoad = 1; let isCodeGenOnly = 1;
}
let SchedRW = [WriteStore] in
class StoreDisp14_64<bits<6> op, string mnem>
    : PARISCInst<(outs), (ins GPRC64:$rs, GPRC64:$base, simm14_64:$off),
                 mnem # "\t$rs, $off($base)", []> {
  bits<5> rs; bits<5> base; bits<14> off;
  let Inst{31-26} = op; let Inst{25-21} = base; let Inst{20-16} = rs;
  let Inst{13-0} = off; let mayStore = 1; let isCodeGenOnly = 1;
}
def LDB64 : LoadDisp14_64<0b010000, "ldb">;   // 0x10
def LDH64 : LoadDisp14_64<0b010001, "ldh">;   // 0x11
def LDW64 : LoadDisp14_64<0b010010, "ldw">;   // 0x12
def STB64 : StoreDisp14_64<0b011000, "stb">;  // 0x18
def STH64 : StoreDisp14_64<0b011001, "sth">;  // 0x19
def STW64 : StoreDisp14_64<0b011010, "stw">;  // 0x1a

// Zero/any-extending sub-word loads: ldb/ldh/ldw zero-extend natively.
// i1 (bool) loads: the byte in memory is 0/1, so ldb already zero-extends it.
def : Pat<(i64 (zextloadi1  i64:$addr)), (LDB64 GPRC64:$addr, 0)>;
def : Pat<(i64 (extloadi1   i64:$addr)), (LDB64 GPRC64:$addr, 0)>;
def : Pat<(i32 (zextloadi1  i64:$addr)),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$addr, 0), GPRC)>;
def : Pat<(i32 (extloadi1   i64:$addr)),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$addr, 0), GPRC)>;
def : Pat<(i64 (zextloadi8  i64:$addr)), (LDB64 GPRC64:$addr, 0)>;
def : Pat<(i64 (extloadi8   i64:$addr)), (LDB64 GPRC64:$addr, 0)>;
def : Pat<(i64 (zextloadi16 i64:$addr)), (LDH64 GPRC64:$addr, 0)>;
def : Pat<(i64 (extloadi16  i64:$addr)), (LDH64 GPRC64:$addr, 0)>;
def : Pat<(i64 (zextloadi32 i64:$addr)), (LDW64 GPRC64:$addr, 0)>;
def : Pat<(i64 (extloadi32  i64:$addr)), (LDW64 GPRC64:$addr, 0)>;
// Sign-extending sub-word loads: load (zero-extended) then extrd,s.
def : Pat<(i64 (sextloadi8  i64:$addr)), (SEXTD8  (LDB64 GPRC64:$addr, 0))>;
def : Pat<(i64 (sextloadi16 i64:$addr)), (SEXTD16 (LDH64 GPRC64:$addr, 0))>;
def : Pat<(i64 (sextloadi32 i64:$addr)), (SEXTD32 (LDW64 GPRC64:$addr, 0))>;
// Truncating stores.
def : Pat<(truncstorei8  i64:$rs, i64:$addr), (STB64 GPRC64:$rs, GPRC64:$addr, 0)>;
def : Pat<(truncstorei16 i64:$rs, i64:$addr), (STH64 GPRC64:$rs, GPRC64:$addr, 0)>;
def : Pat<(truncstorei32 i64:$rs, i64:$addr), (STW64 GPRC64:$rs, GPRC64:$addr, 0)>;

// i32-typed access through a 64-bit pointer (int/char via a wide pointer): load
// into a 64-bit register and reinterpret the low 32 bits as GPRC, or widen an
// i32 value to GPRC64 for the store.  The reinterpreting copies coalesce away.
def : Pat<(i32 (load i64:$addr)),
          (COPY_TO_REGCLASS (LDW64 GPRC64:$addr, 0), GPRC)>;
def : Pat<(i32 (zextloadi8  i64:$addr)),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$addr, 0), GPRC)>;
def : Pat<(i32 (extloadi8   i64:$addr)),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$addr, 0), GPRC)>;
def : Pat<(i32 (zextloadi16 i64:$addr)),
          (COPY_TO_REGCLASS (LDH64 GPRC64:$addr, 0), GPRC)>;
def : Pat<(i32 (extloadi16  i64:$addr)),
          (COPY_TO_REGCLASS (LDH64 GPRC64:$addr, 0), GPRC)>;
def : Pat<(i32 (sextloadi8  i64:$addr)),
          (COPY_TO_REGCLASS (SEXTD8  (LDB64 GPRC64:$addr, 0)), GPRC)>;
def : Pat<(i32 (sextloadi16 i64:$addr)),
          (COPY_TO_REGCLASS (SEXTD16 (LDH64 GPRC64:$addr, 0)), GPRC)>;

def : Pat<(store GPRC:$rs, i64:$addr),
          (STW64 (COPY_TO_REGCLASS GPRC:$rs, GPRC64), GPRC64:$addr, 0)>;
def : Pat<(truncstorei8  i32:$rs, i64:$addr),
          (STB64 (COPY_TO_REGCLASS GPRC:$rs, GPRC64), GPRC64:$addr, 0)>;
def : Pat<(truncstorei16 i32:$rs, i64:$addr),
          (STH64 (COPY_TO_REGCLASS GPRC:$rs, GPRC64), GPRC64:$addr, 0)>;

// The same, with a displacement.
def : Pat<(i64 (zextloadi1  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDB64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i64 (extloadi1   (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDB64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i32 (zextloadi1  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$base, simm14_64:$off), GPRC)>;
def : Pat<(i32 (extloadi1   (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$base, simm14_64:$off), GPRC)>;
def : Pat<(i64 (zextloadi8  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDB64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i64 (extloadi8   (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDB64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i64 (zextloadi16 (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDH64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i64 (extloadi16  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDH64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i64 (zextloadi32 (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDW64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i64 (extloadi32  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (LDW64 GPRC64:$base, simm14_64:$off)>;
def : Pat<(i64 (sextloadi8  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (SEXTD8  (LDB64 GPRC64:$base, simm14_64:$off))>;
def : Pat<(i64 (sextloadi16 (addr14_64 GPRC64:$base, simm14_64:$off))),
          (SEXTD16 (LDH64 GPRC64:$base, simm14_64:$off))>;
def : Pat<(i64 (sextloadi32 (addr14_64 GPRC64:$base, simm14_64:$off))),
          (SEXTD32 (LDW64 GPRC64:$base, simm14_64:$off))>;
def : Pat<(truncstorei8  i64:$rs, (addr14_64 GPRC64:$base, simm14_64:$off)),
          (STB64 GPRC64:$rs, GPRC64:$base, simm14_64:$off)>;
def : Pat<(truncstorei16 i64:$rs, (addr14_64 GPRC64:$base, simm14_64:$off)),
          (STH64 GPRC64:$rs, GPRC64:$base, simm14_64:$off)>;
def : Pat<(truncstorei32 i64:$rs, (addr14_64 GPRC64:$base, simm14_64:$off)),
          (STW64 GPRC64:$rs, GPRC64:$base, simm14_64:$off)>;
def : Pat<(i32 (load (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (LDW64 GPRC64:$base, simm14_64:$off), GPRC)>;
def : Pat<(i32 (zextloadi8  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$base, simm14_64:$off), GPRC)>;
def : Pat<(i32 (extloadi8   (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (LDB64 GPRC64:$base, simm14_64:$off), GPRC)>;
def : Pat<(i32 (zextloadi16 (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (LDH64 GPRC64:$base, simm14_64:$off), GPRC)>;
def : Pat<(i32 (extloadi16  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (LDH64 GPRC64:$base, simm14_64:$off), GPRC)>;
def : Pat<(i32 (sextloadi8  (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (SEXTD8  (LDB64 GPRC64:$base, simm14_64:$off)), GPRC)>;
def : Pat<(i32 (sextloadi16 (addr14_64 GPRC64:$base, simm14_64:$off))),
          (COPY_TO_REGCLASS (SEXTD16 (LDH64 GPRC64:$base, simm14_64:$off)), GPRC)>;
def : Pat<(store GPRC:$rs, (addr14_64 GPRC64:$base, simm14_64:$off)),
          (STW64 (COPY_TO_REGCLASS GPRC:$rs, GPRC64), GPRC64:$base, simm14_64:$off)>;
def : Pat<(truncstorei8  i32:$rs, (addr14_64 GPRC64:$base, simm14_64:$off)),
          (STB64 (COPY_TO_REGCLASS GPRC:$rs, GPRC64), GPRC64:$base, simm14_64:$off)>;
def : Pat<(truncstorei16 i32:$rs, (addr14_64 GPRC64:$base, simm14_64:$off)),
          (STH64 (COPY_TO_REGCLASS GPRC:$rs, GPRC64), GPRC64:$base, simm14_64:$off)>;

//===----------------------------------------------------------------------===//
// Constant materialisation
//===----------------------------------------------------------------------===//

// Small constants fit in a sign-extended 14-bit LDO from R0.
def : Pat<(i32 immSExt14:$imm), (LDO R0, simm14:$imm)>;

//===----------------------------------------------------------------------===//
// Bit-field / shift instructions (stubs -- no patterns yet)
//===----------------------------------------------------------------------===//

// zdep  rs, p, len, rd  -- zero-and-deposit (left shift / zero-extend)
let isCodeGenOnly = 1 in def ZDEP : PARISCInst<(outs GPRC:$rd), (ins GPRC:$rs, deppos:$p, deplen:$len),
    "zdep\t$rs, $p, $len, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs; bits<5> p; bits<5> len;
  let Inst{31-26} = 0b110101;   // 0x35
  let Inst{25-21} = rd;
  let Inst{20-16} = rs;
  let Inst{11}    = 1;
  let Inst{9-5}   = p;
  let Inst{4-0}   = len;
}

// zdepi im, p, len, rd -- a sign-extended 5-bit immediate deposited into a
// zeroed register: a constant that is a run of ones, or a small value,
// shifted, as gcc materialises one.
let isCodeGenOnly = 1, hasSideEffects = 0, SchedRW = [WriteShift] in {
let isReMaterializable = 1, hasSideEffects = 0 in
def ZDEPI : PARISCInst<(outs GPRC:$rd), (ins imm5:$im, deppos:$p, deplen:$len),
    "zdepi\t$im, $p, $len, $rd", []> {
  bits<5> rd; bits<5> im; bits<5> p; bits<5> len;
  let Inst{31-26} = 0b110101;   // 0x35
  let Inst{25-21} = rd;
  let Inst{20-16} = im;
  let Inst{12}    = 1;
  let Inst{11}    = 1;
  let Inst{9-5}   = p;
  let Inst{4-0}   = len;
}
def DEPDIZ64 : PARISCInst<(outs GPRC64:$rd),
                          (ins imm5:$im, depdpos:$pos, shlen6:$len),
                          "depdi,z\t$im, $pos, $len, $rd", []> {
  bits<5> rd; bits<5> im; bits<6> pos; bits<6> len;
  let Inst{31-26} = 0b111101;   // 0x3d
  let Inst{25-21} = rd;
  let Inst{20-16} = im;
  let Inst{15-13} = 0;
  let Inst{12}    = len{5};
  let Inst{11}    = pos{5};
  let Inst{10}    = 0;
  let Inst{9-5}   = pos{4-0};
  let Inst{4-0}   = len{4-0};
}
}

// extru rs, p, len, rd  -- extract unsigned (logical right shift)
// Word extract: opcode 0x34, rs[25:21], rd[20:16], [12:11]=3, sign bit10,
// position p[9:5], length (32-len)[4:0].
let SchedRW = [WriteShift] in
class ExtractW<bit sgn, string mnem>
    : PARISCInst<(outs GPRC:$rd), (ins GPRC:$rs, xpos:$p, deplen:$len),
                 mnem # "\t$rs, $p, $len, $rd", []> {
  bits<5> rd;
  bits<5> rs;
  bits<5> p;
  bits<5> len;
  let Inst{31-26} = 0b110100;   // 0x34
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  // No condition completer: the field has to be pinned, or the decoder reads
  // it as a don't-care and claims the ,cond forms as well.
  let Inst{15-13} = 0;
  let Inst{12} = 1;
  let Inst{11} = 1;             // 3 << 11
  let Inst{10} = sgn;
  let Inst{9-5} = p;
  let Inst{4-0} = len;
}
def EXTRU : ExtractW<0, "extru">;
def EXTR  : ExtractW<1, "extrs">;   // extract signed (arithmetic right shift)

//===----------------------------------------------------------------------===//
// Variable shift instructions (use SAR = shift amount register)
//===----------------------------------------------------------------------===//

// mtsarcm rs  -- move the complement of rs to SAR, PA 2.0 only.  The low five
// bits are then 31 - rs, which the narrow left shifts want.
let isCodeGenOnly = 1 in
def MTSARCM32 : PARISCInst<(outs), (ins GPRC:$rs), "mtsarcm\t$rs", []> {
  let hasSideEffects = 0;
  bits<5> rs;
  let Inst = 0x016018c0;
  let Inst{20-16} = rs;
  let Defs = [SAR];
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

// subi imm, rs, rd  -- rd = sext(imm) - rs  (used to compute 31-n for SHL/SRA)
// The immediate is 11 bits; above it are the condition (15-12) and the trap on
// overflow bit (11), all clear here.
let Defs = [CARRY] in
def SUBI : PARISCInst<(outs GPRC:$rd), (ins imm11:$imm, GPRC:$rs),
    "subi\t$imm, $rs, $rd", []> {
  let hasSideEffects = 0;
  bits<5>  rd;
  bits<11> imm;
  bits<5>  rs;
  let Inst{31-26} = 0b100101;   // 0x25
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{15-11} = 0;
  let Inst{10-0}  = imm;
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

// zvdepi im, len, rd -- zero and deposit immediate variable: rd = the low
// len bits of the sign-extended im, shifted left by 31 - SAR.
// opcode 0x35, rd[25:21], 5-bit signed immediate[20:16], bit12, 32 - len[4:0].
let isCodeGenOnly = 1 in def ZVDEPI : PARISCInst<(outs GPRC:$rd),
    (ins imm5:$im, deplen:$len), "zvdepi\t$im, $len, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> im; bits<5> len;
  let Inst{31-26} = 0b110101;   // 0x35
  let Inst{25-21} = rd;
  let Inst{20-16} = im;
  let Inst{12}    = 1;
  let Uses = [SAR];
  let Inst{15-13} = 0; let Inst{11-5} = 0;
  let Inst{4-0}   = len;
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

// extrw,u rs, %sar, len, rd  -- variable-extract-unsigned: the len bits of rs
// that end at bit SAR (counting from the left).
let isCodeGenOnly = 1 in def VEXTRU : PARISCInst<(outs GPRC:$rd),
    (ins GPRC:$rs, deplen:$len), "extrw,u\t$rs, %sar, $len, $rd", []> {
  let hasSideEffects = 0;
  bits<5> rd; bits<5> rs; bits<5> len;
  let Inst{31-26} = 0b110100;   // 0x34
  let Inst{25-21} = rs;
  let Inst{20-16} = rd;
  let Inst{12}    = 1;
  let Uses = [SAR];
  let Inst{15-13} = 0; let Inst{11-5} = 0;
  let Inst{4-0}   = len;
}

// Sign-extension via extr: extr rs, 31, N, rd sign-extends the low N bits.
def : Pat<(sext_inreg i32:$rs, i8),  (EXTR GPRC:$rs, 31,  8)>;
def : Pat<(sext_inreg i32:$rs, i16), (EXTR GPRC:$rs, 31, 16)>;

// A mask of one bit's value, which the DAG writes as 0 - (x >> P & 1).
def : Pat<(sub 0, (and i32:$rs, 1)), (EXTR GPRC:$rs, 31, 1)>;
foreach P = 1...30 in
def : Pat<(sub 0, (and (srl i32:$rs, (i32 P)), 1)),
          (EXTR GPRC:$rs, !sub(31, P), 1)>;

// Zero-extension (and masking) via extru: extru rs, 31, N, rd clears bits above
// N, in place of materializing the mask.
foreach N = 1...31 in
def : Pat<(and i32:$rs, (i32 !sub(!shl(1, N), 1))), (EXTRU GPRC:$rs, 31, N)>;

// Sign-extending loads: ldb/ldh zero-extend; follow with EXTR (extrs) to sign-extend.
def : Pat<(i32 (sextloadi8  (addr14 GPRC:$base, simm14:$off))),
          (EXTR (LDB GPRC:$base, simm14:$off), 31, 8)>;
def : Pat<(i32 (sextloadi8  i32:$addr)),
          (EXTR (LDB GPRC:$addr, 0), 31, 8)>;
def : Pat<(i32 (sextloadi16 (addr14 GPRC:$base, simm14:$off))),
          (EXTR (LDH GPRC:$base, simm14:$off), 31, 16)>;
def : Pat<(i32 (sextloadi16 i32:$addr)),
          (EXTR (LDH GPRC:$addr, 0), 31, 16)>;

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

let AddedComplexity = 1 in {
def : Pat<(i32 (load (addrx2 GPRC:$b, GPRC:$x))), (LDWX_S GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (zextloadi16 (addrx1 GPRC:$b, GPRC:$x))),
          (LDHX_S GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (extloadi16 (addrx1 GPRC:$b, GPRC:$x))),
          (LDHX_S GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (sextloadi16 (addrx1 GPRC:$b, GPRC:$x))),
          (EXTR (LDHX_S GPRC:$x, GPRC:$b), 31, 16)>;
}
def : Pat<(i32 (load (addrx0 GPRC:$b, GPRC:$x))), (LDWX GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (zextloadi16 (addrx0 GPRC:$b, GPRC:$x))),
          (LDHX GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (extloadi16 (addrx0 GPRC:$b, GPRC:$x))),
          (LDHX GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (sextloadi16 (addrx0 GPRC:$b, GPRC:$x))),
          (EXTR (LDHX GPRC:$x, GPRC:$b), 31, 16)>;
def : Pat<(i32 (zextloadi8 (addrx0 GPRC:$b, GPRC:$x))),
          (LDBX GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (extloadi8 (addrx0 GPRC:$b, GPRC:$x))),
          (LDBX GPRC:$x, GPRC:$b)>;
def : Pat<(i32 (sextloadi8 (addrx0 GPRC:$b, GPRC:$x))),
          (EXTR (LDBX GPRC:$x, GPRC:$b), 31, 8)>;

// The same through a 64-bit pointer.  An i32 result is the low word of the
// loaded register, as for the displacement forms.
multiclass WideIdxLoad<PatFrag ld, ComplexPattern am, Instruction I,
                       Instruction Ext = COPY> {
  if !eq(Ext, COPY) then {
    def : Pat<(i64 (ld (am GPRC64:$b, GPRC64:$x))), (I GPRC64:$x, GPRC64:$b)>;
    def : Pat<(i32 (ld (am GPRC64:$b, GPRC64:$x))),
              (COPY_TO_REGCLASS (I GPRC64:$x, GPRC64:$b), GPRC)>;
  } else {
    def : Pat<(i64 (ld (am GPRC64:$b, GPRC64:$x))),
              (Ext (I GPRC64:$x, GPRC64:$b))>;
    def : Pat<(i32 (ld (am GPRC64:$b, GPRC64:$x))),
              (COPY_TO_REGCLASS (Ext (I GPRC64:$x, GPRC64:$b)), GPRC)>;
  }
}
let AddedComplexity = 1 in {
def : Pat<(i64 (load (addrx3_64 GPRC64:$b, GPRC64:$x))),
          (LDDX_S GPRC64:$x, GPRC64:$b)>;
def : Pat<(i32 (load (addrx2_64 GPRC64:$b, GPRC64:$x))),
          (COPY_TO_REGCLASS (LDWX64_S GPRC64:$x, GPRC64:$b), GPRC)>;
defm : WideIdxLoad<zextloadi32, addrx2_64, LDWX64_S>;
defm : WideIdxLoad<extloadi32, addrx2_64, LDWX64_S>;
defm : WideIdxLoad<sextloadi32, addrx2_64, LDWX64_S, SEXTD32>;
defm : WideIdxLoad<zextloadi16, addrx1_64, LDHX64_S>;
defm : WideIdxLoad<extloadi16, addrx1_64, LDHX64_S>;
defm : WideIdxLoad<sextloadi16, addrx1_64, LDHX64_S, SEXTD16>;
}
def : Pat<(i64 (load (addrx0_64 GPRC64:$b, GPRC64:$x))),
          (LDDX GPRC64:$x, GPRC64:$b)>;
def : Pat<(i32 (load (addrx0_64 GPRC64:$b, GPRC64:$x))),
          (COPY_TO_REGCLASS (LDWX64 GPRC64:$x, GPRC64:$b), GPRC)>;
defm : WideIdxLoad<zextloadi32, addrx0_64, LDWX64>;
defm : WideIdxLoad<extloadi32, addrx0_64, LDWX64>;
defm : WideIdxLoad<sextloadi32, addrx0_64, LDWX64, SEXTD32>;
defm : WideIdxLoad<zextloadi16, addrx0_64, LDHX64>;
defm : WideIdxLoad<extloadi16, addrx0_64, LDHX64>;
defm : WideIdxLoad<sextloadi16, addrx0_64, LDHX64, SEXTD16>;
defm : WideIdxLoad<zextloadi8, addrx0_64, LDBX64>;
defm : WideIdxLoad<extloadi8, addrx0_64, LDBX64>;
defm : WideIdxLoad<sextloadi8, addrx0_64, LDBX64, SEXTD8>;
defm : WideIdxLoad<zextloadi1, addrx0_64, LDBX64>;
defm : WideIdxLoad<extloadi1, addrx0_64, LDBX64>;

//===----------------------------------------------------------------------===//
// Floating-Point Instructions
//===----------------------------------------------------------------------===//

// SDNode type profiles for PARISC-specific FP conversion nodes.
// These nodes model the fcnvxf/fcnvfxt instructions that operate on
// integer bits stored in FP registers.
def SDT_PARISC_SintToFP32 : SDTypeProfile<1, 1,
    [SDTCisVT<0, f32>, SDTCisVT<1, f32>]>;
def SDT_PARISC_SintToFP64 : SDTypeProfile<1, 1,
    [SDTCisVT<0, f64>, SDTCisVT<1, f32>]>;
def SDT_PARISC_FPToSint32 : SDTypeProfile<1, 1,
    [SDTCisVT<0, f32>, SDTCisVT<1, f32>]>;
def SDT_PARISC_FPToSint64 : SDTypeProfile<1, 1,
    [SDTCisVT<0, f32>, SDTCisVT<1, f64>]>;

// PARISCISD::SINT_TO_FP32/64: convert i32 bits in FP reg -> float/double
def PARISCsint_to_fp32 : SDNode<"PARISCISD::SINT_TO_FP32", SDT_PARISC_SintToFP32>;
def PARISCsint_to_fp64 : SDNode<"PARISCISD::SINT_TO_FP64", SDT_PARISC_SintToFP64>;
// PARISCISD::FP_TO_SINT32/64: convert float/double -> i32 bits in FP reg (truncate)
def PARISCfp_to_sint32 : SDNode<"PARISCISD::FP_TO_SINT32", SDT_PARISC_FPToSint32>;
def PARISCfp_to_sint64 : SDNode<"PARISCISD::FP_TO_SINT64", SDT_PARISC_FPToSint64>;

// Wide-mode i64 variants: the 64-bit integer bit pattern lives in an f64 FP
// register (fldds/fstds).
def SDT_PARISC_SintToFP32_D : SDTypeProfile<1, 1,
    [SDTCisVT<0, f32>, SDTCisVT<1, f64>]>;  // i64 bits -> f32
def SDT_PARISC_SintToFP64_D : SDTypeProfile<1, 1,
    [SDTCisVT<0, f64>, SDTCisVT<1, f64>]>;  // i64 bits -> f64
def SDT_PARISC_FPToSint64_F : SDTypeProfile<1, 1,
    [SDTCisVT<0, f64>, SDTCisFP<1>]>;       // f32/f64 -> i64 bits
def PARISCsint_to_fp32_d : SDNode<"PARISCISD::SINT_TO_FP32_D", SDT_PARISC_SintToFP32_D>;
def PARISCsint_to_fp64_d : SDNode<"PARISCISD::SINT_TO_FP64_D", SDT_PARISC_SintToFP64_D>;
def PARISCfp_to_sint64_f32 : SDNode<"PARISCISD::FP_TO_SINT64_F32", SDT_PARISC_FPToSint64_F>;
def PARISCfp_to_sint64_f64 : SDNode<"PARISCISD::FP_TO_SINT64_F64", SDT_PARISC_FPToSint64_F>;

// PA 2.0's unsigned forms, with the same types.
def PARISCuint_to_fp32 : SDNode<"PARISCISD::UINT_TO_FP32", SDT_PARISC_SintToFP32>;
def PARISCuint_to_fp64 : SDNode<"PARISCISD::UINT_TO_FP64", SDT_PARISC_SintToFP64>;
def PARISCfp_to_uint32 : SDNode<"PARISCISD::FP_TO_UINT32", SDT_PARISC_FPToSint32>;
def PARISCfp_to_uint64 : SDNode<"PARISCISD::FP_TO_UINT64", SDT_PARISC_FPToSint64>;
def PARISCuint_to_fp32_d : SDNode<"PARISCISD::UINT_TO_FP32_D", SDT_PARISC_SintToFP32_D>;
def PARISCuint_to_fp64_d : SDNode<"PARISCISD::UINT_TO_FP64_D", SDT_PARISC_SintToFP64_D>;
def PARISCfp_to_uint64_f32 : SDNode<"PARISCISD::FP_TO_UINT64_F32", SDT_PARISC_FPToSint64_F>;
def PARISCfp_to_uint64_f64 : SDNode<"PARISCISD::FP_TO_UINT64_F64", SDT_PARISC_FPToSint64_F>;

// FP loads -- PA-RISC FP short memory uses a 5-bit signed displacement.
// FP short-displacement load/store: opcode 9 (word) / 11 (double), base[25:21],
// 5-bit displacement [20:16], short-form bit12, store bit9, freg[4:0].
let SchedRW = [WriteFPLoad] in
class FPLoadShort<bits<6> opc, RegisterClass RC, string mnem>
    : PARISCInst<(outs RC:$rd), (ins GPRC:$base, imm5:$off),
                 mnem # "\t$off($base), $rd", []> {
  bits<6> rd;
  bits<5> base;
  bits<5> off;
  let Inst{31-26} = opc;
  let Inst{25-21} = base;
  let Inst{20-16} = off;
  let Inst{12}    = 1;
  // No base modify; the ,ma and ,mb forms are separate defs or none.  Bit 6 is
  // the right half of a word register.  Bits 11-10 are the cache hint, which
  // only the carriers below name.
  let Inst{13} = 0; let Inst{11-10} = 0; let Inst{9-7} = 0;
  let Inst{6} = rd{5}; let Inst{5} = 0;
  let Inst{4-0}   = rd{4-0};
  let mayLoad = 1;
}
let SchedRW = [WriteFPStore] in
class FPStoreShort<bits<6> opc, RegisterClass RC, string mnem>
    : PARISCInst<(outs), (ins RC:$rs, GPRC:$base, imm5:$off),
                 mnem # "\t$rs, $off($base)", []> {
  bits<6> rs;
  bits<5> base;
  bits<5> off;
  let Inst{31-26} = opc;
  let Inst{25-21} = base;
  let Inst{20-16} = off;
  let Inst{12}    = 1;
  let Inst{9}     = 1;
  let Inst{13} = 0; let Inst{11-10} = 0; let Inst{8-7} = 0;
  let Inst{6} = rs{5}; let Inst{5} = 0;
  let Inst{4-0}   = rs{4-0};
  let mayStore = 1;
}

def FLDWS : FPLoadShort<9,  FPR32, "fldws">;
def FLDDS : FPLoadShort<11, FPR64, "fldds">;

// FP stores
def FSTWS : FPStoreShort<9,  FPR32, "fstws">;
def FSTDS : FPStoreShort<11, FPR64, "fstds">;

// PA 2.0's FP loads and stores with a long displacement, 14 bits in narrow mode
// and 16 in wide like ldw's and ldd's, which GNU as picks
// for fldd/fstd/fldw/fstw when the displacement does not fit the short form.
// The doubleword forms share ldd's and std's opcodes, told apart by bit 1; the
// word forms have opcodes of their own, which ldw and stw share with bit 2
// set.  Bit 1 of those is the right half of the register, which the W classes
// give it.
let SchedRW = [WriteFPLoad] in
class FPLoadLong<bits<6> opc, RegisterClass RC, Operand ImmOp, string mnem,
                 dag Outs = (outs RC:$rd)>
    : PARISCInst<Outs, (ins GPRC:$base, ImmOp:$off),
                 mnem # "\t$off($base), $rd", []> {
  bits<6> rd; bits<5> base; bits<16> off;
  let Inst{31-26} = opc; let Inst{25-21} = base; let Inst{20-16} = rd{4-0};
  let Inst{15-0} = off;
  let mayLoad = 1;
}
class FPLoadLongW<bits<6> opc, string mnem, dag Outs = (outs FPR32:$rd)>
    : FPLoadLong<opc, FPR32, disp16_w, mnem, Outs> {
  let Inst{1} = rd{5};
}
let SchedRW = [WriteFPStore] in
class FPStoreLong<bits<6> opc, RegisterClass RC, Operand ImmOp, string mnem,
                  dag Outs = (outs)>
    : PARISCInst<Outs, (ins RC:$rs, GPRC:$base, ImmOp:$off),
                 mnem # "\t$rs, $off($base)", []> {
  bits<6> rs; bits<5> base; bits<16> off;
  let Inst{31-26} = opc; let Inst{25-21} = base; let Inst{20-16} = rs{4-0};
  let Inst{15-0} = off;
  let mayStore = 1;
}
class FPStoreLongW<bits<6> opc, string mnem, dag Outs = (outs)>
    : FPStoreLong<opc, FPR32, disp16_w, mnem, Outs> {
  let Inst{1} = rs{5};
}
// Bit 2 without bit 3 is ,mb's without ,ma's, which the architecture ignores
// here as ldd does.
let Inst{3} = 0, Inst{2} = ?, Inst{1} = 1 in {  // no base modify; not ldd/std
def FLDD : FPLoadLong<0x14, FPR64, disp16_d, "fldd">;
def FSTD : FPStoreLong<0x1c, FPR64, disp16_d, "fstd">;
}
let Inst{2} = 0 in {                   // not ldw/stw
def FLDW : FPLoadLongW<0x17, "fldw">;
def FSTW : FPStoreLongW<0x1f, "fstw">;
}
// The long forms with base modify, which GNU as picks for ,ma and ,mb as it
// does the others.  fldw and fstw have majors of their own for them, 0x16 and
// 0x1e; fldd and fstd set bit 3.  Bit 2 is ,mb, and either completer takes a
// displacement of either sign.
let Inst{2} = 0 in {
def FLDWL_MA : FPLoadLongW<0x16, "fldw,ma">;
def FSTWL_MA : FPStoreLongW<0x1e, "fstw,ma">;
}
let Inst{2} = 1 in {
def FLDWL_MB : FPLoadLongW<0x16, "fldw,mb">;
def FSTWL_MB : FPStoreLongW<0x1e, "fstw,mb">;
}
let Inst{3-1} = 0b101 in {
def FLDDL_MA : FPLoadLong<0x14, FPR64, disp16_d, "fldd,ma">;
def FSTDL_MA : FPStoreLong<0x1c, FPR64, disp16_d, "fstd,ma">;
}
let Inst{3-1} = 0b111 in {
def FLDDL_MB : FPLoadLong<0x14, FPR64, disp16_d, "fldd,mb">;
def FSTDL_MB : FPStoreLong<0x1c, FPR64, disp16_d, "fstd,mb">;
}

// The forms above as PARISCBaseModify uses them, for a step too long for the
// short forms, with the write of the base.
let isCodeGenOnly = 1, hasSideEffects = 0 in {
let Constraints = "$base = $wb" in {
let SchedRW = [WriteBaseMod, WriteFPLoad] in {
let Inst{2} = 0 in
def FLDWL_MA_WB : FPLoadLongW<0x16, "fldw,ma", (outs GPRC:$wb, FPR32:$rd)>;
let Inst{2} = 1 in
def FLDWL_MB_WB : FPLoadLongW<0x16, "fldw,mb", (outs GPRC:$wb, FPR32:$rd)>;
let Inst{3-1} = 0b101 in
def FLDDL_MA_WB : FPLoadLong<0x14, FPR64, disp16_d, "fldd,ma",
                             (outs GPRC:$wb, FPR64:$rd)>;
let Inst{3-1} = 0b111 in
def FLDDL_MB_WB : FPLoadLong<0x14, FPR64, disp16_d, "fldd,mb",
                             (outs GPRC:$wb, FPR64:$rd)>;
}
let SchedRW = [WriteBaseMod, WriteFPStore] in {
let Inst{2} = 0 in
def FSTWL_MA_WB : FPStoreLongW<0x1e, "fstw,ma", (outs GPRC:$wb)>;
let Inst{2} = 1 in
def FSTWL_MB_WB : FPStoreLongW<0x1e, "fstw,mb", (outs GPRC:$wb)>;
let Inst{3-1} = 0b101 in
def FSTDL_MA_WB : FPStoreLong<0x1c, FPR64, disp16_d, "fstd,ma", (outs GPRC:$wb)>;
let Inst{3-1} = 0b111 in
def FSTDL_MB_WB : FPStoreLong<0x1c, FPR64, disp16_d, "fstd,mb", (outs GPRC:$wb)>;
}
}
// The sign of the displacement picks ,ma or ,mb.
let Constraints = "$b = $wb" in {
let SchedRW = [WriteBaseMod, WriteLoad], mayLoad = 1 in
def LDWM_WB : LoadWordM<"ldw${off:M}", 0b010011, (outs GPRC:$wb, GPRC:$t)>;
let SchedRW = [WriteBaseMod, WriteStore], mayStore = 1 in
def STWM_WB : StoreWordM<"stw${off:M}", 0b011011, (outs GPRC:$wb)>;
}
}

// The FP loads and stores naming a space register, which the short forms keep
// in [15:14] and the long ones there too in narrow mode.  The records above
// leave those bits clear.  $m is the base modify of the short forms, bit 1
// modify and bit 0 before, and their cache hint in bits 3-2.
def fpmodify : Operand<i32> {
  let PrintMethod = "printFPModify";
}
class FPShortSR<bits<6> opc, bit store, string mnem, dag outs, dag iops,
                string ops>
    : PARISCInst<outs, !con(iops, (ins fpmodify:$m)), mnem # "$m\t" # ops, []> {
  bits<6> fr; bits<2> s; bits<5> b; bits<5> off; bits<4> m;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = off;
  let Inst{15-14} = s; let Inst{13} = m{0}; let Inst{12} = 1;
  let Inst{11-10} = m{3-2}; let Inst{9} = store; let Inst{8-7} = 0;
  let Inst{6} = fr{5}; let Inst{5} = m{1}; let Inst{4-0} = fr{4-0};
  let mayLoad = !not(store); let mayStore = store;
}
// The indexed FP loads and stores with a cache hint.  $m is bit 0 scale, bit 1
// modify and bits 3-2 the hint.
def fpidxmodify : Operand<i32> {
  let PrintMethod = "printFPIdxModify";
}
class FPIdxHint<bits<6> opc, bit store, string mnem, dag outs, dag iops,
                string ops>
    : PARISCInst<outs, !con(iops, (ins fpidxmodify:$m)), mnem # "$m\t" # ops,
                 []> {
  bits<6> fr; bits<5> x; bits<2> s; bits<5> b; bits<4> m;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = x;
  let Inst{15-14} = s; let Inst{13} = m{0}; let Inst{12} = 0;
  let Inst{11-10} = m{3-2}; let Inst{9} = store; let Inst{8-7} = 0;
  let Inst{6} = !if(!eq(opc, 9), fr{5}, 0); let Inst{5} = m{1};
  let Inst{4-0} = fr{4-0};
  let mayLoad = !not(store); let mayStore = store;
}
class FPLongSR<bits<6> opc, bit store, string mnem, dag outs, dag ins,
               string ops>
    : PARISCInst<outs, ins, mnem # "\t" # ops, []> {
  bits<6> fr; bits<2> s; bits<5> b; bits<14> off;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = fr{4-0};
  let Inst{15-14} = s; let Inst{13-0} = off;
  let mayLoad = !not(store); let mayStore = store;
}
// The word forms, whose bit 1 is the right half of the register.
class FPLongSRW<bits<6> opc, bit store, string mnem, dag outs, dag ins,
                string ops>
    : FPLongSR<opc, store, mnem, outs, ins, ops> {
  let Inst{1} = fr{5};
}
let isCodeGenOnly = 1 in {
def FLDWS_SR : FPShortSR<9, 0, "fldw", (outs FPR32:$fr),
                         (ins spacesel2:$s, GPRC:$b, imm5:$off),
                         "$off($s$b), $fr">;
def FLDDS_SR : FPShortSR<11, 0, "fldd", (outs FPR64:$fr),
                         (ins spacesel2:$s, GPRC:$b, imm5:$off),
                         "$off($s$b), $fr">;
def FSTWS_SR : FPShortSR<9, 1, "fstw", (outs),
                         (ins FPR32:$fr, spacesel2:$s, GPRC:$b, imm5:$off),
                         "$fr, $off($s$b)">;
def FSTDS_SR : FPShortSR<11, 1, "fstd", (outs),
                         (ins FPR64:$fr, spacesel2:$s, GPRC:$b, imm5:$off),
                         "$fr, $off($s$b)">;
def FLDWX_H : FPIdxHint<9, 0, "fldwx", (outs FPR32:$fr),
                        (ins GPRC:$x, spacesel2:$s, GPRC:$b), "$x($s$b), $fr">;
def FLDDX_H : FPIdxHint<11, 0, "flddx", (outs FPR64:$fr),
                        (ins GPRC:$x, spacesel2:$s, GPRC:$b), "$x($s$b), $fr">;
def FSTWX_H : FPIdxHint<9, 1, "fstwx", (outs),
                        (ins FPR32:$fr, GPRC:$x, spacesel2:$s, GPRC:$b),
                        "$fr, $x($s$b)">;
def FSTDX_H : FPIdxHint<11, 1, "fstdx", (outs),
                        (ins FPR64:$fr, GPRC:$x, spacesel2:$s, GPRC:$b),
                        "$fr, $x($s$b)">;
// The coprocessor loads and stores, cldw, cldd, cstw and cstd: the FP forms'
// words with the unit in bits 8-6 and a register number in bits 4-0, which
// GNU as writes as a general register.  Units 0 and 1 are the FP
// coprocessor's, so a word form's units 0 and 1 and a doubleword form's unit
// 0 are fldw and fldd; the disassembler decodes the other units' words as
// these.
class CopShort<bits<6> opc, bit store, string mnem, dag outs, dag iops,
               string ops>
    : PARISCInst<outs, !con(iops, (ins fpmodify:$m)),
                 mnem # ",$uid$m\t" # ops, []> {
  bits<5> t; bits<3> uid; bits<2> s; bits<5> b; bits<5> off; bits<4> m;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = off;
  let Inst{15-14} = s; let Inst{13} = m{0}; let Inst{12} = 1;
  let Inst{11-10} = m{3-2}; let Inst{9} = store; let Inst{8-6} = uid;
  let Inst{5} = m{1}; let Inst{4-0} = t;
  let mayLoad = !not(store); let mayStore = store; let hasSideEffects = 1;
}
class CopIdx<bits<6> opc, bit store, string mnem, dag outs, dag iops,
             string ops>
    : PARISCInst<outs, !con(iops, (ins fpidxmodify:$m)),
                 mnem # ",$uid$m\t" # ops, []> {
  bits<5> t; bits<3> uid; bits<5> x; bits<2> s; bits<5> b; bits<4> m;
  let SchedRW = !if(store, [WriteFPStore], [WriteFPLoad]);
  let Inst{31-26} = opc; let Inst{25-21} = b; let Inst{20-16} = x;
  let Inst{15-14} = s; let Inst{13} = m{0}; let Inst{12} = 0;
  let Inst{11-10} = m{3-2}; let Inst{9} = store; let Inst{8-6} = uid;
  let Inst{5} = m{1}; let Inst{4-0} = t;
  let mayLoad = !not(store); let mayStore = store; let hasSideEffects = 1;
}
def CLDWS : CopShort<9, 0, "cldw", (outs GPRC:$t),
                     (ins i32imm:$uid, spacesel2:$s, GPRC:$b, imm5:$off),
                     "$off($s$b), $t">;
def CLDDS : CopShort<11, 0, "cldd", (outs GPRC:$t),
                     (ins i32imm:$uid, spacesel2:$s, GPRC:$b, imm5:$off),
                     "$off($s$b), $t">;
def CSTWS : CopShort<9, 1, "cstw", (outs),
                     (ins GPRC:$t, i32imm:$uid, spacesel2:$s, GPRC:$b,
                          imm5:$off),
                     "$t, $off($s$b)">;
def CSTDS : CopShort<11, 1, "cstd", (outs),
                     (ins GPRC:$t, i32imm:$uid, spacesel2:$s, GPRC:$b,
                          imm5:$off),
                     "$t, $off($s$b)">;
def CLDWX : CopIdx<9, 0, "cldw", (outs GPRC:$t),
                   (ins i32imm:$uid, GPRC:$x, spacesel2:$s, GPRC:$b),
                   "$x($s$b), $t">;
def CLDDX : CopIdx<11, 0, "cldd", (outs GPRC:$t),
                   (ins i32imm:$uid, GPRC:$x, spacesel2:$s, GPRC:$b),
                   "$x($s$b), $t">;
def CSTWX : CopIdx<9, 1, "cstw", (outs),
                   (ins GPRC:$t, i32imm:$uid, GPRC:$x, spacesel2:$s, GPRC:$b),
                   "$t, $x($s$b)">;
def CSTDX : CopIdx<11, 1, "cstd", (outs),
                   (ins GPRC:$t, i32imm:$uid, GPRC:$x, spacesel2:$s, GPRC:$b),
                   "$t, $x($s$b)">;
// PA 1.x's quad stores, opcode 0x0f, which the kernel emulates.  There are no
// quad loads, and the stores take no cache hint.
let Inst{11-10} = 0 in {
def FSTQS_SR : FPShortSR<15, 1, "fstqs", (outs),
                         (ins FPR64:$fr, spacesel2:$s, GPRC:$b, imm5:$off),
                         "$fr, $off($s$b)">;
def FSTQX_H : FPIdxHint<15, 1, "fstqx", (outs),
                        (ins FPR64:$fr, GPRC:$x, spacesel2:$s, GPRC:$b),
                        "$fr, $x($s$b)">;
}
let Inst{2} = 0 in {
def FLDW_SR : FPLongSRW<0x17, 0, "fldw", (outs FPR32:$fr),
                       (ins spacesel2:$s, GPRC:$b, simm14_w:$off),
                       "$off($s$b), $fr">;
def FSTW_SR : FPLongSRW<0x1f, 1, "fstw", (outs),
                       (ins FPR32:$fr, spacesel2:$s, GPRC:$b, simm14_w:$off),
                       "$fr, $off($s$b)">;
}
let Inst{3-2} = 0, Inst{1} = 1 in {
def FLDD_SR : FPLongSR<0x14, 0, "fldd", (outs FPR64:$fr),
                       (ins spacesel2:$s, GPRC:$b, simm14_d:$off),
                       "$off($s$b), $fr">;
def FSTD_SR : FPLongSR<0x1c, 1, "fstd", (outs),
                       (ins FPR64:$fr, spacesel2:$s, GPRC:$b, simm14_d:$off),
                       "$fr, $off($s$b)">;
}
multiclass FPLongModifySR<bits<6> wopc, bits<6> dopc, bit store, string ma> {
  defvar sfx = !if(store, "", ", $fr");
  defvar pfx = !if(store, "$fr, ", "");
  let Inst{2} = !eq(ma, "mb") in
  def W : FPLongSRW<wopc, store, !if(store, "fstw,", "fldw,") # ma,
                   !if(store, (outs), (outs FPR32:$fr)),
                   !con(!if(store, (ins FPR32:$fr), (ins)),
                        (ins spacesel2:$s, GPRC:$b, simm14_w:$off)),
                   pfx # "$off($s$b)" # sfx>;
  let Inst{3} = 1, Inst{2} = !eq(ma, "mb"), Inst{1} = 1 in
  def D : FPLongSR<dopc, store, !if(store, "fstd,", "fldd,") # ma,
                   !if(store, (outs), (outs FPR64:$fr)),
                   !con(!if(store, (ins FPR64:$fr), (ins)),
                        (ins spacesel2:$s, GPRC:$b, simm14_d:$off)),
                   pfx # "$off($s$b)" # sfx>;
}
defm FLD_MA_SR : FPLongModifySR<0x16, 0x14, 0, "ma">;
defm FLD_MB_SR : FPLongModifySR<0x16, 0x14, 0, "mb">;
defm FST_MA_SR : FPLongModifySR<0x1e, 0x1c, 1, "ma">;
defm FST_MB_SR : FPLongModifySR<0x1e, 0x1c, 1, "mb">;
}

// FP load patterns: small offsets use the 5-bit form; larger offsets require
// the caller to compute the address in a GR first (addr form, offset=0).
def : Pat<(f32 (load (addr5 GPRC:$base, simm5:$off))),
          (FLDWS GPRC:$base, simm5:$off)>;
def : Pat<(f32 (load i32:$addr)), (FLDWS GPRC:$addr, 0)>;
def : Pat<(f64 (load (addr5 GPRC:$base, simm5:$off))),
          (FLDDS GPRC:$base, simm5:$off)>;
def : Pat<(f64 (load i32:$addr)), (FLDDS GPRC:$addr, 0)>;
let AddedComplexity = 1 in {
def : Pat<(f32 (load (addrx2 GPRC:$b, GPRC:$x))),
          (FLDWX_S GPRC:$x, -1, GPRC:$b)>;
def : Pat<(f64 (load (addrx3 GPRC:$b, GPRC:$x))),
          (FLDDX_S GPRC:$x, -1, GPRC:$b)>;
}
def : Pat<(f32 (load (addrx0 GPRC:$b, GPRC:$x))), (FLDWX GPRC:$x, -1, GPRC:$b)>;
def : Pat<(f64 (load (addrx0 GPRC:$b, GPRC:$x))), (FLDDX GPRC:$x, -1, GPRC:$b)>;
// FP stores have the indexed forms integer stores lack.
let AddedComplexity = 1 in {
def : Pat<(store FPR32:$rs, (addrx2 GPRC:$b, GPRC:$x)),
          (FSTWX_S FPR32:$rs, GPRC:$x, -1, GPRC:$b)>;
def : Pat<(store FPR64:$rs, (addrx3 GPRC:$b, GPRC:$x)),
          (FSTDX_S FPR64:$rs, GPRC:$x, -1, GPRC:$b)>;
}
def : Pat<(store FPR32:$rs, (addrx0 GPRC:$b, GPRC:$x)),
          (FSTWX FPR32:$rs, GPRC:$x, -1, GPRC:$b)>;
def : Pat<(store FPR64:$rs, (addrx0 GPRC:$b, GPRC:$x)),
          (FSTDX FPR64:$rs, GPRC:$x, -1, GPRC:$b)>;
// Wide, the index and base are reinterpreted as GPRC, as for fldws above.
let AddedComplexity = 1 in {
def : Pat<(f32 (load (addrx2_64 GPRC64:$b, GPRC64:$x))),
          (FLDWX_S (COPY_TO_REGCLASS GPRC64:$x, GPRC), -1,
                   (COPY_TO_REGCLASS GPRC64:$b, GPRC))>;
def : Pat<(f64 (load (addrx3_64 GPRC64:$b, GPRC64:$x))),
          (FLDDX_S (COPY_TO_REGCLASS GPRC64:$x, GPRC), -1,
                   (COPY_TO_REGCLASS GPRC64:$b, GPRC))>;
}
def : Pat<(f32 (load (addrx0_64 GPRC64:$b, GPRC64:$x))),
          (FLDWX (COPY_TO_REGCLASS GPRC64:$x, GPRC), -1,
                 (COPY_TO_REGCLASS GPRC64:$b, GPRC))>;
def : Pat<(f64 (load (addrx0_64 GPRC64:$b, GPRC64:$x))),
          (FLDDX (COPY_TO_REGCLASS GPRC64:$x, GPRC), -1,
                 (COPY_TO_REGCLASS GPRC64:$b, GPRC))>;

// FP store patterns
def : Pat<(store FPR32:$rs, (addr5 GPRC:$base, simm5:$off)),
          (FSTWS FPR32:$rs, GPRC:$base, simm5:$off)>;
def : Pat<(store FPR32:$rs, i32:$addr),
          (FSTWS FPR32:$rs, GPRC:$addr, 0)>;
def : Pat<(store FPR64:$rs, (addr5 GPRC:$base, simm5:$off)),
          (FSTDS FPR64:$rs, GPRC:$base, simm5:$off)>;
def : Pat<(store FPR64:$rs, i32:$addr),
          (FSTDS FPR64:$rs, GPRC:$addr, 0)>;

// Wide-mode: the address is a 64-bit register; the FP mem ops use it as a base
// (same physical registers), so reinterpret the GPRC64 address as GPRC.
def : Pat<(f32 (load i64:$addr)),
          (FLDWS (COPY_TO_REGCLASS GPRC64:$addr, GPRC), 0)>;
def : Pat<(f64 (load i64:$addr)),
          (FLDDS (COPY_TO_REGCLASS GPRC64:$addr, GPRC), 0)>;
def : Pat<(store FPR32:$rs, i64:$addr),
          (FSTWS FPR32:$rs, (COPY_TO_REGCLASS GPRC64:$addr, GPRC), 0)>;
def : Pat<(store FPR64:$rs, i64:$addr),
          (FSTDS FPR64:$rs, (COPY_TO_REGCLASS GPRC64:$addr, GPRC), 0)>;
def : Pat<(f32 (load (addr5_64 GPRC64:$base, simm5:$off))),
          (FLDWS (COPY_TO_REGCLASS GPRC64:$base, GPRC), simm5:$off)>;
def : Pat<(f64 (load (addr5_64 GPRC64:$base, simm5:$off))),
          (FLDDS (COPY_TO_REGCLASS GPRC64:$base, GPRC), simm5:$off)>;
def : Pat<(store FPR32:$rs, (addr5_64 GPRC64:$base, simm5:$off)),
          (FSTWS FPR32:$rs, (COPY_TO_REGCLASS GPRC64:$base, GPRC), simm5:$off)>;
def : Pat<(store FPR64:$rs, (addr5_64 GPRC64:$base, simm5:$off)),
          (FSTDS FPR64:$rs, (COPY_TO_REGCLASS GPRC64:$base, GPRC), simm5:$off)>;
def : Pat<(f32 (load (addrfpw_64 GPRC:$base, disp16_w:$off))),
          (FLDW GPRC:$base, disp16_w:$off)>;
def : Pat<(f64 (load (addrfpd_64 GPRC:$base, disp16_d:$off))),
          (FLDD GPRC:$base, disp16_d:$off)>;
def : Pat<(store FPR32:$rs, (addrfpw_64 GPRC:$base, disp16_w:$off)),
          (FSTW FPR32:$rs, GPRC:$base, disp16_w:$off)>;
def : Pat<(store FPR64:$rs, (addrfpd_64 GPRC:$base, disp16_d:$off)),
          (FSTD FPR64:$rs, GPRC:$base, disp16_d:$off)>;

let Predicates = [NotWide, HasPA20Insns], AddedComplexity = 5 in {
def : Pat<(f32 (load (addrfpw GPRC:$base, disp16_w:$off))),
          (FLDW GPRC:$base, disp16_w:$off)>;
def : Pat<(f64 (load (addrfpd GPRC:$base, disp16_d:$off))),
          (FLDD GPRC:$base, disp16_d:$off)>;
def : Pat<(store FPR32:$rs, (addrfpw GPRC:$base, disp16_w:$off)),
          (FSTW FPR32:$rs, GPRC:$base, disp16_w:$off)>;
def : Pat<(store FPR64:$rs, (addrfpd GPRC:$base, disp16_d:$off)),
          (FSTD FPR64:$rs, GPRC:$base, disp16_d:$off)>;
}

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

// xmpyu fra, frb, frt -- fixed-point unsigned multiply on the FP unit.  The two
// source operands hold 32-bit integers in FP-register halves (FPR32); the
// 64-bit product lands in an FPR64.  Implements i32 multiply without $$mulI.
// Bit 12 is the right half of frb and bit 7 of fra, as in the other 0x0e
// operations.
let SchedRW = [WriteFPMulDbl] in
def XMPYU : PARISCInst<(outs FPR64:$frt), (ins FPR32:$fra, FPR32:$frb),
    "xmpyu\t$fra, $frb, $frt",
    [(set FPR64:$frt, (PARISCxmpyu FPR32:$fra, FPR32:$frb))]> {
  bits<5> frt;
  bits<6> fra;
  bits<6> frb;
  let Inst{31-26} = 0b001110;         // opcode 0x0e
  let Inst{25-21} = fra{4-0};
  let Inst{20-16} = frb{4-0};
  let Inst{15-13} = 0b010;            // xmpyu sub-opcode (0x238)
  let Inst{12}    = frb{5};
  let Inst{11-8}  = 0b0111;
  let Inst{7}     = fra{5};
  let Inst{6-5}   = 0;
  let Inst{4-0}   = frt;
}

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
def FMPYFADD_SGL  : FMPYFADDOp<FPR32LR, "fmpyfadd,sgl", 0, 0>;
def FMPYFADD_DBL  : FMPYFADDOp<FPR64, "fmpyfadd,dbl", 1, 0>;
def FMPYNFADD_SGL : FMPYFADDOp<FPR32LR, "fmpynfadd,sgl", 0, 1>;
def FMPYNFADD_DBL : FMPYFADDOp<FPR64, "fmpynfadd,dbl", 1, 1>;
// Code generation's twins on the allocatable left halves.
let isCodeGenOnly = 1 in {
def FMPYFADD_SGL_L  : FMPYFADDOp<FPR32, "fmpyfadd,sgl", 0, 0>;
def FMPYNFADD_SGL_L : FMPYFADDOp<FPR32, "fmpynfadd,sgl", 0, 1>;
}
let Predicates = [HasPA20Insns] in {
def : Pat<(fma f32:$a, f32:$b, f32:$c), (FMPYFADD_SGL_L $a, $b, $c)>;
def : Pat<(fma f64:$a, f64:$b, f64:$c), (FMPYFADD_DBL $a, $b, $c)>;
// rm1 * rm2 negated, plus ra: either multiplicand negated.
def : Pat<(fma (fneg f32:$a), f32:$b, f32:$c), (FMPYNFADD_SGL_L $a, $b, $c)>;
def : Pat<(fma (fneg f64:$a), f64:$b, f64:$c), (FMPYNFADD_DBL $a, $b, $c)>;
def : Pat<(fma f32:$a, (fneg f32:$b), f32:$c), (FMPYNFADD_SGL_L $a, $b, $c)>;
def : Pat<(fma f64:$a, (fneg f64:$b), f64:$c), (FMPYNFADD_DBL $a, $b, $c)>;
}

// fmpyadd/fmpysub rm1, rm2, tm, ra, ta: PA 1.1's two operations in one word,
// tm = rm1 * rm2 and ta = ta +/- ra.  The five fields are five bits, so the
// single-precision form names fr16-fr31 only, with the right half in the
// field's top bit.  Assembler and disassembler only.
def FPR32Hi : RegisterOperand<FPR32LR> {
  let DecoderMethod = "decodeFPR32Hi";
}
class FMPYADDOp<RegisterOperand RC, string op, bit sub, bit sgl>
    : PARISCInst<(outs), (ins RC:$rm1, RC:$rm2, RC:$tm, RC:$ra, RC:$ta),
                 op # "\t$rm1, $rm2, $tm, $ra, $ta", []> {
  bits<6> rm1; bits<6> rm2; bits<6> tm; bits<6> ra; bits<6> ta;
  let SchedRW = [!if(sgl, WriteFPMulSgl, WriteFPMulDbl)];
  let hasSideEffects = 0;
  let Inst{31} = sub; let Inst{30-26} = 0b00110;
  let Inst{25-21} = !if(sgl, {rm1{5}, rm1{3-0}}, rm1{4-0});
  let Inst{20-16} = !if(sgl, {rm2{5}, rm2{3-0}}, rm2{4-0});
  let Inst{15-11} = !if(sgl, {ta{5}, ta{3-0}}, ta{4-0});
  let Inst{10-6} = !if(sgl, {ra{5}, ra{3-0}}, ra{4-0});
  let Inst{5} = sgl;
  let Inst{4-0} = !if(sgl, {tm{5}, tm{3-0}}, tm{4-0});
}
def FMPYADD_SGL : FMPYADDOp<FPR32Hi, "fmpyadd,sgl", 0, 1>;
def FMPYADD_DBL : FMPYADDOp<RegisterOperand<FPR64>, "fmpyadd,dbl", 0, 0>;
def FMPYSUB_SGL : FMPYADDOp<FPR32Hi, "fmpysub,sgl", 1, 1>;
def FMPYSUB_DBL : FMPYADDOp<RegisterOperand<FPR64>, "fmpysub,dbl", 1, 0>;

// The single-precision operations in opcode 0x0e, whose register fields have
// a bit for the half: bit 7 for r1, bit 12 for r2 and bit 6 for the result.
// GNU as picks them when an operand names a right half, and the 0x0c forms
// otherwise, and so does the assembler; codegen uses the 0x0c forms.  A double
// operand leaves its half bit clear.
class FP0EOp<dag outs, dag ins, string asm> : PARISCInst<outs, ins, asm, []> {
  let Inst{31-26} = 0b001110;
  let Inst{5} = 0;
}
class FPARITH32E<string op, bits<2> subop>
    : FP0EOp<(outs FPR32LR:$rd), (ins FPR32LR:$r1, FPR32LR:$r2),
             op # "\t$r1, $r2, $rd"> {
  bits<6> rd; bits<6> r1; bits<6> r2;
  let SchedRW = [WriteFPALU];
  let Inst{25-21} = r1{4-0}; let Inst{20-16} = r2{4-0};
  let Inst{15} = 0; let Inst{14-13} = subop; let Inst{12} = r2{5};
  let Inst{11} = 0; let Inst{10-9} = 0b11; let Inst{8} = 0;
  let Inst{7} = r1{5}; let Inst{6} = rd{5}; let Inst{4-0} = rd{4-0};
}
class FPUnaryE<string op, bits<3> op3>
    : FP0EOp<(outs FPR32LR:$rd), (ins FPR32LR:$r1), op # "\t$r1, $rd"> {
  bits<6> rd; bits<6> r1;
  let SchedRW = [WriteFPALU];
  let Inst{25-21} = r1{4-0}; let Inst{20-16} = 0;
  let Inst{15-13} = op3; let Inst{12-8} = 0;
  let Inst{7} = r1{5}; let Inst{6} = rd{5}; let Inst{4-0} = rd{4-0};
}
class FPConvE<RegisterClass RCd, RegisterClass RCs, string op, bits<8> sub>
    : FP0EOp<(outs RCd:$rd), (ins RCs:$r1), op # "\t$r1, $rd"> {
  bits<6> rd; bits<6> r1;
  let SchedRW = [WriteFPALU];
  let Inst{25-21} = r1{4-0}; let Inst{20-17} = 0; let Inst{16-9} = sub;
  let Inst{8} = 0; let Inst{7} = r1{5}; let Inst{6} = rd{5};
  let Inst{4-0} = rd{4-0};
}
class FCMP32E<string cond, bits<5> cv>
    : FP0EOp<(outs), (ins FPR32LR:$r1, FPR32LR:$r2),
             "fcmp,sgl," # cond # "\t$r1, $r2"> {
  bits<6> r1; bits<6> r2;
  let SchedRW = [WriteFPCmp];
  let Inst{25-21} = r1{4-0}; let Inst{20-16} = r2{4-0};
  let Inst{15-13} = 0; let Inst{12} = r2{5}; let Inst{11} = 0;
  let Inst{10-9} = 0b10; let Inst{8} = 0; let Inst{7} = r1{5};
  let Inst{6} = 0; let Inst{4-0} = cv;
  let Defs = [FPSR];
}

def FADD_SGL_E : FPARITH32E<"fadd,sgl", 0>;
def FSUB_SGL_E : FPARITH32E<"fsub,sgl", 1>;
def FMPY_SGL_E : FPARITH32E<"fmpy,sgl", 2>;
def FDIV_SGL_E : FPARITH32E<"fdiv,sgl", 3>;
def FCPY_SGL_E : FPUnaryE<"fcpy,sgl", 2>;
def FABS_SGL_E : FPUnaryE<"fabs,sgl", 3>;
def FSQRT_SGL_E : FPUnaryE<"fsqrt,sgl", 4>;
def FCNVFF_SGL_DBL_E : FPConvE<FPR64, FPR32LR, "fcnvff,sgl,dbl", 0x11>;
def FCNVFF_DBL_SGL_E : FPConvE<FPR32LR, FPR64, "fcnvff,dbl,sgl", 0x05>;
def FCNVXF_SGL_SGL_E : FPConvE<FPR32LR, FPR32LR, "fcnvxf,sgl,sgl", 0x41>;
def FCNVXF_SGL_DBL_E : FPConvE<FPR64, FPR32LR, "fcnvxf,sgl,dbl", 0x51>;
def FCNVFXT_SGL_SGL_E : FPConvE<FPR32LR, FPR32LR, "fcnvfxt,sgl,sgl", 0xC1>;
def FCNVFXT_DBL_SGL_E : FPConvE<FPR32LR, FPR64, "fcnvfxt,dbl,sgl", 0xC5>;
def FCNVXF_DBL_SGL_E : FPConvE<FPR32LR, FPR64, "fcnvxf,dbl,sgl", 0x45>;
def FCNVFXT_SGL_DBL_E : FPConvE<FPR64, FPR32LR, "fcnvfxt,sgl,dbl", 0xD1>;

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

// Patterns for PARISCISD conversion nodes -> machine instructions.
def : Pat<(PARISCsint_to_fp32 FPR32:$r1), (FCNVXF_SGL_SGL FPR32:$r1)>;
def : Pat<(PARISCsint_to_fp64 FPR32:$r1), (FCNVXF_SGL_DBL FPR32:$r1)>;
def : Pat<(PARISCfp_to_sint32 FPR32:$r1), (FCNVFXT_SGL_SGL FPR32:$r1)>;
def : Pat<(PARISCfp_to_sint64 FPR64:$r1), (FCNVFXT_DBL_SGL FPR64:$r1)>;
def : Pat<(PARISCsint_to_fp32_d FPR64:$r1), (FCNVXF_DBL_SGL FPR64:$r1)>;
def : Pat<(PARISCsint_to_fp64_d FPR64:$r1), (FCNVXF_DBL_DBL FPR64:$r1)>;
def : Pat<(PARISCfp_to_sint64_f32 FPR32:$r1), (FCNVFXT_SGL_DBL FPR32:$r1)>;
def : Pat<(PARISCfp_to_sint64_f64 FPR64:$r1), (FCNVFXT_DBL_DBL FPR64:$r1)>;

// The rest of the conversions, as GNU as takes them: fcnvfx (which rounds as
// the FPSR says), a format converted to itself, and the quad format, which the
// kernel emulates.  None is selected.  A single-precision operand in a right
// half needs the 0x0e form, which exists whenever one side is sgl.
defvar FCnvOps = ["FF", "XF", "FX", "FXT"];
defvar FCnvFmts = ["SGL", "DBL", "", "QUAD"];
let SchedRW = [WriteFPALU] in
foreach op = 0-3 in
foreach sf = [0, 1, 3] in
foreach df = [0, 1, 3] in {
  defvar name = !strconcat("FCNV", FCnvOps[op], "_", FCnvFmts[sf], "_",
                           FCnvFmts[df]);
  defvar asm = !tolower(!strconcat("fcnv", FCnvOps[op], ",", FCnvFmts[sf], ",",
                                   FCnvFmts[df]));
  defvar sub = !or(!shl(op, 6), !shl(df, 4), !shl(sf, 2), 1);
  if !not(!exists<Instruction>(name)) then
    def name : FPConv<!if(!eq(df, 0), FPR32, FPR64),
                      !if(!eq(sf, 0), FPR32, FPR64), asm, [], sub>;
  if !and(!not(!exists<Instruction>(name # "_E")),
          !or(!eq(sf, 0), !eq(df, 0))) then
    def name # "_E" : FPConvE<!if(!eq(df, 0), FPR32LR, FPR64),
                              !if(!eq(sf, 0), FPR32LR, FPR64), asm, sub>;
}

// PA 2.0's unsigned conversions, which only the fcnv spelling names (an
// unsigned word is uw, doubleword udw, quadword uqw): uw to a float is sub-op
// 5, a float to uw 6, and with ,t (truncating) 7.  Sub-op bit 2 is Inst{17}.
defvar FCnvUFmts = ["UW", "UDW", "", "UQW"];
let Inst{17} = 1, SchedRW = [WriteFPALU] in
foreach op = 1-3 in
foreach sf = [0, 1, 3] in
foreach df = [0, 1, 3] in {
  defvar name = !cond(!eq(op, 1) : !strconcat("FCNV_", FCnvUFmts[sf], "_",
                                              FCnvFmts[df]),
                      !eq(op, 2) : !strconcat("FCNV_", FCnvFmts[sf], "_",
                                              FCnvUFmts[df]),
                      true : !strconcat("FCNV_T_", FCnvFmts[sf], "_",
                                        FCnvUFmts[df]));
  defvar asm = !tolower(!subst("_", ",", name));
  defvar sub = !or(!shl(op, 6), !shl(df, 4), !shl(sf, 2), 1);
  def name : FPConv<!if(!eq(df, 0), FPR32, FPR64),
                    !if(!eq(sf, 0), FPR32, FPR64), asm, [], sub>;
  if !or(!eq(sf, 0), !eq(df, 0)) then
    def name # "_E" : FPConvE<!if(!eq(df, 0), FPR32LR, FPR64),
                              !if(!eq(sf, 0), FPR32LR, FPR64), asm, sub>;
}

let Predicates = [HasPA20Insns] in {
def : Pat<(PARISCuint_to_fp32 FPR32:$r1), (FCNV_UW_SGL FPR32:$r1)>;
def : Pat<(PARISCuint_to_fp64 FPR32:$r1), (FCNV_UW_DBL FPR32:$r1)>;
def : Pat<(PARISCfp_to_uint32 FPR32:$r1), (FCNV_T_SGL_UW FPR32:$r1)>;
def : Pat<(PARISCfp_to_uint64 FPR64:$r1), (FCNV_T_DBL_UW FPR64:$r1)>;
def : Pat<(PARISCuint_to_fp32_d FPR64:$r1), (FCNV_UDW_SGL FPR64:$r1)>;
def : Pat<(PARISCuint_to_fp64_d FPR64:$r1), (FCNV_UDW_DBL FPR64:$r1)>;
def : Pat<(PARISCfp_to_uint64_f32 FPR32:$r1), (FCNV_T_SGL_UDW FPR32:$r1)>;
def : Pat<(PARISCfp_to_uint64_f64 FPR64:$r1), (FCNV_T_DBL_UDW FPR64:$r1)>;
}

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
// The inverses of = and <>, for a compare whose branch is taken when it fails.
let isCodeGenOnly = 1 in {
def FCMP_UNE_SGL : FCMP32<"!=", 26>;  def FCMP_UNE_DBL : FCMP64<"!=", 26>;
def FCMP_UEQ_SGL : FCMP32<"!<>", 7>;  def FCMP_UEQ_DBL : FCMP64<"!<>", 7>;
}
// Their 0x0e twins, which take either half.
def FCMP_EQ_SGL_E : FCMP32E<"=", 4>;
def FCMP_NE_SGL_E : FCMP32E<"<>", 25>;
def FCMP_LT_SGL_E : FCMP32E<"<", 9>;
def FCMP_LE_SGL_E : FCMP32E<"<=", 13>;
def FCMP_GT_SGL_E : FCMP32E<">", 17>;
def FCMP_GE_SGL_E : FCMP32E<">=", 21>;
def FCMP_ORD_SGL_E : FCMP32E<"!?", 28>;
def FCMP_UNO_SGL_E : FCMP32E<"?", 2>;
def FCMP_NOT_GT_SGL_E : FCMP32E<"!>", 15>;
def FCMP_NOT_LT_SGL_E : FCMP32E<"!<", 23>;
def FCMP_NOT_GE_SGL_E : FCMP32E<"!>=", 11>;
def FCMP_NOT_LE_SGL_E : FCMP32E<"!<=", 19>;
// The other twenty conditions, which only hand-written assembly uses.  The
// names are GNU as's, indexed by the condition field.
defvar FCmpCondNames = [
  "false?",
  "false",
  "?",
  "!<=>",
  "=",
  "=t",
  "?=",
  "!<>",
  "!?>=",
  "<",
  "?<",
  "!>=",
  "!?>",
  "<=",
  "?<=",
  "!>",
  "!?<=",
  ">",
  "?>",
  "!<=",
  "!?<",
  ">=",
  "?>=",
  "!<",
  "!?=",
  "<>",
  "!=",
  "!=t",
  "!?",
  "<=>",
  "true?",
  "true"
];
foreach cv = [0, 1, 3, 5, 6, 7, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 27, 29, 30, 31] in {
  def FCMP_C # cv # _SGL : FCMP32<FCmpCondNames[cv], cv>;
  def FCMP_C # cv # _DBL : FCMP64<FCmpCondNames[cv], cv>;
  def FCMP_C # cv # _SGL_E : FCMP32E<FCmpCondNames[cv], cv>;
}

// The quad format, which the kernel emulates and nothing selects.  The 0x0e
// form has no quad: its format field is one bit.
let Inst{12} = 1 in
foreach cv = 0-31 in
  def FCMP_C # cv # _QUAD : FPCmp<FPR64, "quad", FCmpCondNames[cv], cv, 1>;

// fcmp r1,r2,c: PA 2.0's compare into one of the seven compare-queue bits
// rather than C, written into [15:13] as c+1.  Only assembled and
// disassembled, so the condition is an operand rather than a record each, and
// the words decode from a table of their own once the plain forms refuse them.
def fcmpcond : Operand<i32> { let PrintMethod = "printFCmpCond"; }
def fcmpqueue : Operand<i32> { let PrintMethod = "printFCmpQueue"; }
let DecoderNamespace = "PARISCFCmpQueue", SchedRW = [WriteFPCmp],
    Defs = [FPSR] in {
class FPCmpQueue<RegisterClass RC, string fmt, bits<2> f>
    : PARISCInst<(outs), (ins RC:$r1, RC:$r2, fcmpcond:$cond, fcmpqueue:$y),
                 "fcmp," # fmt # ",$cond\t$r1, $r2, $y", []> {
  bits<5> r1;
  bits<5> r2;
  bits<5> cond;
  bits<3> y;
  let Inst{31-26} = 0b001100;
  let Inst{25-21} = r1;
  let Inst{20-16} = r2;
  let Inst{15-13} = y;
  let Inst{12-11} = f;
  let Inst{10-9}  = 0b10;
  let Inst{8-5}   = 0;
  let Inst{4-0}   = cond;
}
def FCMPQ_SGL  : FPCmpQueue<FPR32, "sgl", 0>;
def FCMPQ_DBL  : FPCmpQueue<FPR64, "dbl", 1>;
def FCMPQ_QUAD : FPCmpQueue<FPR64, "quad", 3>;
def FCMPQ_SGL_E
    : FP0EOp<(outs), (ins FPR32LR:$r1, FPR32LR:$r2, fcmpcond:$cond,
                          fcmpqueue:$y),
             "fcmp,sgl,$cond\t$r1, $r2, $y"> {
  bits<6> r1; bits<6> r2; bits<5> cond; bits<3> y;
  let Inst{25-21} = r1{4-0}; let Inst{20-16} = r2{4-0};
  let Inst{15-13} = y; let Inst{12} = r2{5}; let Inst{11} = 0;
  let Inst{10-9} = 0b10; let Inst{8} = 0; let Inst{7} = r1{5};
  let Inst{6} = 0; let Inst{4-0} = cond;
}
}

// frem and frnd, which only hand-written assembly uses.  frem is the IEEE
// remainder, not fmod, so it takes no pattern.  frem is the two-source class's
// sub-op 4, and frnd the one-source class's op 5.
let Pattern = []<dag> in {
let SchedRW = [WriteFPDivSgl], Inst{15} = 1 in {
def FREM_SGL : FPARITH32<"frem,sgl", frem, 0>;
def FREM_SGL_E : FPARITH32E<"frem,sgl", 0>;
}
let SchedRW = [WriteFPDivDbl], Inst{15} = 1 in
def FREM_DBL : FPARITH64<"frem,dbl", frem, 0>;

// The two-source ops in the quad format, which the kernel emulates.
let Inst{12-11} = 0b11 in {
let SchedRW = [WriteFPALU] in {
def FADD_QUAD : FPARITH64<"fadd,quad", fadd, 0>;
def FSUB_QUAD : FPARITH64<"fsub,quad", fsub, 1>;
}
let SchedRW = [WriteFPMulDbl] in
def FMPY_QUAD : FPARITH64<"fmpy,quad", fmul, 2>;
let SchedRW = [WriteFPDivDbl] in {
def FDIV_QUAD : FPARITH64<"fdiv,quad", fdiv, 3>;
let Inst{15} = 1 in
def FREM_QUAD : FPARITH64<"frem,quad", frem, 0>;
}
}
}
let SchedRW = [WriteFPALU] in {
def FRND_SGL : FPUnary<FPR32, "frnd,sgl", [], 5, 0b00>;
def FRND_DBL : FPUnary<FPR64, "frnd,dbl", [], 5, 0b01>;
def FRND_SGL_E : FPUnaryE<"frnd,sgl", 5>;
}

// PA 2.0's fneg and fnegabs, the one-source class's ops 6 and 7.
let SchedRW = [WriteFPALU] in {
def FNEG_SGL : FPUnary<FPR32, "fneg,sgl", [], 6, 0b00>;
def FNEG_DBL : FPUnary<FPR64, "fneg,dbl", [], 6, 0b01>;
def FNEG_SGL_E : FPUnaryE<"fneg,sgl", 6>;
def FNEGABS_SGL : FPUnary<FPR32, "fnegabs,sgl", [], 7, 0b00>;
def FNEGABS_DBL : FPUnary<FPR64, "fnegabs,dbl", [], 7, 0b01>;
def FNEGABS_SGL_E : FPUnaryE<"fnegabs,sgl", 7>;
}

// The double-precision operations in opcode 0x0e: the format bit, Inst{11},
// set and the half bits clear, as qemu decodes them.  GNU as writes a double
// operation in 0x0c, and so does the assembler, which picks an FP op's record
// by its mnemonic and takes an _E twin only for a single-precision right half.
class FP0EDblOp<dag outs, dag ins, string asm, bits<3> sub, bits<2> cls>
    : FP0EOp<outs, ins, asm> {
  bits<5> r1;
  let Inst{25-21} = r1; let Inst{15-13} = sub; let Inst{12-11} = 0b01;
  let Inst{10-9} = cls; let Inst{8-6} = 0;
}
class FPARITH64E<string op, bits<3> sub>
    : FP0EDblOp<(outs FPR64:$rd), (ins FPR64:$r1, FPR64:$r2),
                op # "\t$r1, $r2, $rd", sub, 0b11> {
  bits<5> r2; bits<5> rd;
  let Inst{20-16} = r2; let Inst{4-0} = rd;
}
class FPUnaryDE<string op, bits<3> sub>
    : FP0EDblOp<(outs FPR64:$rd), (ins FPR64:$r1), op # "\t$r1, $rd", sub,
                0b00> {
  bits<5> rd;
  let Inst{20-16} = 0; let Inst{4-0} = rd;
}
class FCMP64E<string cond, bits<5> cv>
    : FP0EDblOp<(outs), (ins FPR64:$r1, FPR64:$r2),
                "fcmp,dbl," # cond # "\t$r1, $r2", 0, 0b10> {
  bits<5> r2;
  let Inst{20-16} = r2; let Inst{4-0} = cv;
}

let SchedRW = [WriteFPALU] in {
def FADD_DBL_E : FPARITH64E<"fadd,dbl", 0>;
def FSUB_DBL_E : FPARITH64E<"fsub,dbl", 1>;
def FCPY_DBL_E : FPUnaryDE<"fcpy,dbl", 2>;
def FABS_DBL_E : FPUnaryDE<"fabs,dbl", 3>;
def FSQRT_DBL_E : FPUnaryDE<"fsqrt,dbl", 4>;
def FRND_DBL_E : FPUnaryDE<"frnd,dbl", 5>;
def FNEG_DBL_E : FPUnaryDE<"fneg,dbl", 6>;
def FNEGABS_DBL_E : FPUnaryDE<"fnegabs,dbl", 7>;
}
let SchedRW = [WriteFPMulDbl] in
def FMPY_DBL_E : FPARITH64E<"fmpy,dbl", 2>;
let SchedRW = [WriteFPDivDbl] in {
def FDIV_DBL_E : FPARITH64E<"fdiv,dbl", 3>;
def FREM_DBL_E : FPARITH64E<"frem,dbl", 4>;
}

let SchedRW = [WriteFPCmp], Defs = [FPSR] in {
foreach cv = 0-31 in
  def FCMP_C # cv # _DBL_E : FCMP64E<FCmpCondNames[cv], cv>;
let DecoderNamespace = "PARISCFCmpQueue" in
def FCMPQ_DBL_E
    : FP0EDblOp<(outs), (ins FPR64:$r1, FPR64:$r2, fcmpcond:$cond,
                             fcmpqueue:$y),
                "fcmp,dbl,$cond\t$r1, $r2, $y", 0, 0b10> {
  bits<5> r2; bits<5> cond; bits<3> y;
  let Inst{20-16} = r2; let Inst{15-13} = y; let Inst{4-0} = cond;
}
}

// The conversions between two doubles, whose sub-op is the 0x0c form's.
// fcnvff has none.
foreach op = 1-3 in {
  defvar n = FCnvOps[op];
  def "FCNV" # n # "_DBL_DBL_E"
      : FPConvE<FPR64, FPR64, !tolower("fcnv" # n # ",dbl,dbl"),
                !or(!shl(op, 6), 0x15)>;
}
let Inst{17} = 1 in {
def FCNV_UDW_DBL_E : FPConvE<FPR64, FPR64, "fcnv,udw,dbl", 0x55>;
def FCNV_DBL_UDW_E : FPConvE<FPR64, FPR64, "fcnv,dbl,udw", 0x95>;
def FCNV_T_DBL_UDW_E : FPConvE<FPR64, FPR64, "fcnv,t,dbl,udw", 0xd5>;
}

// The one-source ops in the quad format, which GNU as takes and no PA-RISC
// processor implements: they trap to the kernel's emulation.  A quad names
// an even-odd pair by its first register.
let SchedRW = [WriteFPALU] in {
def FCPY_QUAD    : FPUnary<FPR64, "fcpy,quad", [], 2, 0b11>;
def FABS_QUAD    : FPUnary<FPR64, "fabs,quad", [], 3, 0b11>;
def FSQRT_QUAD   : FPUnary<FPR64, "fsqrt,quad", [], 4, 0b11>;
def FRND_QUAD    : FPUnary<FPR64, "frnd,quad", [], 5, 0b11>;
def FNEG_QUAD    : FPUnary<FPR64, "fneg,quad", [], 6, 0b11>;
def FNEGABS_QUAD : FPUnary<FPR64, "fnegabs,quad", [], 7, 0b11>;
}
let Predicates = [HasPA20Insns] in {
def : Pat<(fneg f32:$a), (FNEG_SGL $a)>;
def : Pat<(fneg f64:$a), (FNEG_DBL $a)>;
def : Pat<(fneg (fabs f32:$a)), (FNEGABS_SGL $a)>;
def : Pat<(fneg (fabs f64:$a)), (FNEGABS_DBL $a)>;
}

// FTEST: reads T-bit from FPSR; if T-bit clear, nullifies the next instruction.
def FTEST : PARISCInst<(outs), (ins), "ftest", []> {
  let Inst = 0x30002420;
  let Uses = [FPSR];
  let hasSideEffects = 1;
}

// FTESTBR: `ftest` followed by `b $dst` and a nop, emitted as a single unit.
//
// FTEST nullifies the branch when the FP condition is true, so control falls
// through to the next block; when the condition is false the branch to $dst is
// taken.  That makes the pair behave as a conditional branch, so it must be
// modeled as one non-barrier terminator: describing the `b` on its own as an
// unconditional barrier leaves the fall-through successor unreachable in the
// CFG, and the resulting bogus liveness lets the register allocator reuse
// registers that are still live across the diamond.
//
// Keeping the two in one instruction also guarantees nothing is ever scheduled
// between the ftest and the branch it nullifies.  The AsmPrinter emits the
// nop in the branch's slot.
def FTESTBR : PARISCInst<(outs), (ins brtarget:$dst), "", []> {
  let Uses = [FPSR];
  let isBranch = 1;
  let isTerminator = 1;
  let isBarrier = 0;
  let hasSideEffects = 1;
  let isCodeGenOnly = 1;
  let Size = 12;                // ftest + b + nop
  let Inst = 0;                 // expanded by the AsmPrinter
}

// FCMPBR32/64: `fcmp,$cmp_opc $lhs, $rhs`, `ftest` and `b $dst`.  The branch
// is taken when the comparison is false, so a branch on a condition compares
// with its inverse.  One terminator, as FTESTBR, and carrying its compare, so
// that analyzeBranch can reverse it and the compare cannot be separated from
// the test.
let isBranch = 1, isTerminator = 1, isBarrier = 0, isCodeGenOnly = 1,
    Defs = [FPSR], Size = 16, Inst = 0 in {
def FCMPBR32 : PARISCInst<(outs),
    (ins FPR32:$lhs, FPR32:$rhs, brtarget:$dst, i32imm:$cmp_opc), "", []>;
def FCMPBR64 : PARISCInst<(outs),
    (ins FPR64:$lhs, FPR64:$rhs, brtarget:$dst, i32imm:$cmp_opc), "", []>;
}

// PARISC_FSEL32/64: FP select pseudo -- compare two FP values using an FP
// compare opcode (stored as an i32imm), then select one of two FP results.
// Expanded to a diamond BB structure via EmitInstrWithCustomInserter.
let isCodeGenOnly = 1 in def PARISC_FSEL32 : PARISCInst<
    (outs FPR32:$dst),
    (ins FPR32:$lhs, FPR32:$rhs, FPR32:$trueV, FPR32:$falseV, i32imm:$cmp_opc),
    "", []> {
  let usesCustomInserter = 1;
  let Inst = 0;
}

let isCodeGenOnly = 1 in def PARISC_FSEL64 : PARISCInst<
    (outs FPR64:$dst),
    (ins FPR64:$lhs, FPR64:$rhs, FPR64:$trueV, FPR64:$falseV, i32imm:$cmp_opc),
    "", []> {
  let usesCustomInserter = 1;
  let Inst = 0;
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
