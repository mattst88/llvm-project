//===-- PARISCRegisterBanks.td - Describe the PA-RISC banks *- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
//
//===----------------------------------------------------------------------===//
//
// Define the PA-RISC register banks used for GlobalISel.  A value lives either
// in a general register or in a floating-point one.  PA-RISC has no move
// between the two banks, so crossing them costs a round trip through memory --
// which is why the two are kept strictly apart here.
//
//===----------------------------------------------------------------------===//

def GPRRegBank : RegisterBank<"GPR", [GPRC, GPRC64, GR64]>;
def FPRRegBank : RegisterBank<"FPR", [FPR64, FPR32]>;
