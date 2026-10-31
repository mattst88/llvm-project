//===-- PARISCSchedule.td - PARISC Scheduling Definitions --*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
//
//===----------------------------------------------------------------------===//
//
// The scheduling classes shared by every PA-RISC processor model.  They follow
// the "type" instruction attribute that gcc/config/pa/pa.md uses to drive its
// own pipeline descriptions, so the per-processor latencies below can be taken
// from that same well-tested source.
//
//===----------------------------------------------------------------------===//

// Integer.
def WriteALU    : SchedWrite;   // add, sub, logical, compare
def WriteShift  : SchedWrite;   // extract, deposit, shift
def WriteLoad   : SchedWrite;
def WriteStore  : SchedWrite;
def WriteBaseMod : SchedWrite;  // the base written by ,ma and ,mb
def WriteBranch : SchedWrite;
def WriteMilli  : SchedWrite;   // $$mulI, $$divI, ... millicode calls

// Floating point.  Single and double precision are separated because the
// divide and square root units differ sharply between them.
def WriteFPCmp     : SchedWrite;
def WriteFPALU     : SchedWrite;
def WriteFPMulSgl  : SchedWrite;
def WriteFPMulDbl  : SchedWrite;
def WriteFPDivSgl  : SchedWrite;
def WriteFPDivDbl  : SchedWrite;
def WriteFPSqrtSgl : SchedWrite;
def WriteFPSqrtDbl : SchedWrite;
def WriteFPLoad    : SchedWrite;
def WriteFPStore   : SchedWrite;

//===----------------------------------------------------------------------===//
// The generic model, used when no -mcpu is given.
//
// CompleteModel is 0 because only the instruction classes that carry SchedRW
// annotations are described; the assembler-only instructions are not.
//===----------------------------------------------------------------------===//

def PARISCGenericModel : SchedMachineModel {
  let CompleteModel = 0;
}

include "PARISCScheduleP7000.td"
include "PARISCScheduleP7100.td"
include "PARISCScheduleP7100LC.td"
include "PARISCScheduleP8000.td"
