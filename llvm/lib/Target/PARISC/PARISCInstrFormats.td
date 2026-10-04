//===-- PARISCInstrFormats.td - PARISC Instruction Formats -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// Base class for all PARISC instructions (32-bit big-endian fixed-width).
class PARISCInst<dag outs, dag ins, string asmstr, list<dag> pattern>
    : Instruction {
  field bits<32> Inst;
  let Namespace = "PARISC";
  let Size = 4;
  dag OutOperandList = outs;
  dag InOperandList  = ins;
  let AsmString = asmstr;
  let Pattern = pattern;
  let DecoderNamespace = "PARISC";
}

// Pseudo instructions: no encoding, used only by the codegen.
class Pseudo<dag outs, dag ins, string asmstr, list<dag> pattern = []>
    : PARISCInst<outs, ins, asmstr, pattern> {
  let isPseudo = 1;
  let isCodeGenOnly = 1;
}
