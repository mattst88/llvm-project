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
include "PARISCInstrGISel.td"
include "PARISCCombine.td"
include "PARISCRegisterBanks.td"

defm : RemapAllTargetPseudoPointerOperands<GPRC>;

def PARISCInstrInfo : InstrInfo;

//===----------------------------------------------------------------------===//
// PA-RISC processors.
//===----------------------------------------------------------------------===//

// PA 1.1 baseline (no additional features).  The 7200 and 7300LC share the
// 7100LC pipeline description, as they do in GCC.
def : ProcessorModel<"generic",  PARISCGenericModel,  []>;
def : ProcessorModel<"pa7000",   PARISCP7000Model,    []>;
def : ProcessorModel<"pa7100",   PARISCP7100Model,    []>;
def : ProcessorModel<"pa7100lc", PARISCP7100LCModel,  []>;
def : ProcessorModel<"pa7200",   PARISCP7100LCModel,  []>;
def : ProcessorModel<"pa7300lc", PARISCP7100LCModel,  []>;

// PA 2.0 processors.
def : ProcessorModel<"pa8000",   PARISCP8000Model, [FeaturePA20]>;
def : ProcessorModel<"pa8200",   PARISCP8000Model, [FeaturePA20]>;
def : ProcessorModel<"pa8500",   PARISCP8000Model, [FeaturePA20]>;
def : ProcessorModel<"pa8700",   PARISCP8000Model, [FeaturePA20]>;
def : ProcessorModel<"pa8800",   PARISCP8000Model, [FeaturePA20]>;
def : ProcessorModel<"pa8900",   PARISCP8000Model, [FeaturePA20]>;

//===----------------------------------------------------------------------===//
// Target declaration.
//===----------------------------------------------------------------------===//

def PARISC : Target {
  let InstructionSet = PARISCInstrInfo;
  let AllowRegisterRenaming = 1;
}
