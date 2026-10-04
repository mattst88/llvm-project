//===-- PARISCInstrInfo.td - PARISC Instruction Definitions -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "PARISCInstrFormats.td"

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
// NOP
//===----------------------------------------------------------------------===//

// or %r0,%r0,%r0 -- canonical NOP encoding
def NOP : PARISCInst<(outs), (ins), "nop", []> {
  let Inst = 0x08000240;
  let hasSideEffects = 0;
}
