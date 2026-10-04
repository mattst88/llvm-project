//===-- PARISCInstrGISel.td - PA-RISC GlobalISel pseudos ---*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// PA-RISC GlobalISel target pseudo instructions.
//
//===----------------------------------------------------------------------===//

class PARISCGenericInstruction : GenericInstruction {
  let Namespace = "PARISC";
}

// fcnvxf and fcnvfxt convert between a float and an integer that is itself
// held in a floating-point register.  The integer gets there, or leaves, by a
// store and a load: there is no move between the register files.  The
// legalizer builds that round trip around these, so both operands are in the
// floating-point bank and the integer's type is only its width.
def G_PARISC_FCNVXF : PARISCGenericInstruction {
  let OutOperandList = (outs type0:$dst);
  let InOperandList = (ins type1:$src);
  let hasSideEffects = 0;
}

def G_PARISC_FCNVFXT : PARISCGenericInstruction {
  let OutOperandList = (outs type0:$dst);
  let InOperandList = (ins type1:$src);
  let hasSideEffects = 0;
}

// xmpyu multiplies two words held in floating-point registers into a
// doubleword there.  PA-RISC has no multiply in the general registers.
def G_PARISC_XMPYU : PARISCGenericInstruction {
  let OutOperandList = (outs type0:$dst);
  let InOperandList = (ins type1:$src1, type1:$src2);
  let hasSideEffects = 0;
}

def : GINodeEquiv<G_PARISC_XMPYU, PARISCxmpyu>;
def : GINodeEquiv<G_PARISC_FCNVXF, PARISCsint_to_fp32>;
def : GINodeEquiv<G_PARISC_FCNVXF, PARISCsint_to_fp64>;
def : GINodeEquiv<G_PARISC_FCNVXF, PARISCsint_to_fp32_d>;
def : GINodeEquiv<G_PARISC_FCNVXF, PARISCsint_to_fp64_d>;
def : GINodeEquiv<G_PARISC_FCNVFXT, PARISCfp_to_sint32>;
def : GINodeEquiv<G_PARISC_FCNVFXT, PARISCfp_to_sint64>;
def : GINodeEquiv<G_PARISC_FCNVFXT, PARISCfp_to_sint64_f32>;
def : GINodeEquiv<G_PARISC_FCNVFXT, PARISCfp_to_sint64_f64>;
