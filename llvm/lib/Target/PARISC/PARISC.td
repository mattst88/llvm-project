//===-- PARISC.td - Describe the PARISC Target Machine -----*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"

include "PARISCFeatures.td"
include "PARISCRegisterInfo.td"
include "PARISCCallingConv.td"
// The scheduling classes come first: the instruction definitions refer to them
// through SchedRW.
include "PARISCSchedule.td"
include "PARISCInstrInfo.td"

defm : RemapAllTargetPseudoPointerOperands<GPRC>;

def PARISCInstrInfo : InstrInfo;

//===----------------------------------------------------------------------===//
// PA-RISC processors.
//===----------------------------------------------------------------------===//

// PA 1.1 baseline (no additional features).
def : ProcessorModel<"generic",  PARISCGenericModel, []>;
def : ProcessorModel<"pa7000",   PARISCGenericModel, []>;
def : ProcessorModel<"pa7100",   PARISCGenericModel, []>;
def : ProcessorModel<"pa7100lc", PARISCGenericModel, []>;
def : ProcessorModel<"pa7200",   PARISCGenericModel, []>;
def : ProcessorModel<"pa7300lc", PARISCGenericModel, []>;

// PA 2.0 processors.
def : ProcessorModel<"pa8000",   PARISCGenericModel, [FeaturePA20]>;
def : ProcessorModel<"pa8200",   PARISCGenericModel, [FeaturePA20]>;
def : ProcessorModel<"pa8500",   PARISCGenericModel, [FeaturePA20]>;
def : ProcessorModel<"pa8700",   PARISCGenericModel, [FeaturePA20]>;

//===----------------------------------------------------------------------===//
// Target declaration.
//===----------------------------------------------------------------------===//

def PARISC : Target {
  let InstructionSet = PARISCInstrInfo;
}
