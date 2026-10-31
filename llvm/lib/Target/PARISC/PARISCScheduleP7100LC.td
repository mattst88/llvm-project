//===-- PARISCScheduleP7100LC.td - PA 7100LC Scheduling ----*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
//
//===----------------------------------------------------------------------===//
//
// The PA 7100LC (PCX-L) and its descendants the 7200 and 7300LC have two
// integer pipelines, but only the second one reaches memory and performs
// shifts.  Latencies follow the "pa7100lc" automaton in gcc/config/pa/pa.md,
// which the 7200 and 7300LC share.
//
// As GCC notes, double precision multiplies lock the whole CPU for a cycle and
// divide/square root lock it for 7 (single) or 14 (double) cycles.  There is
// no way to schedule around either, so neither is modelled: multiplies are
// treated as ordinary floating-point ALU operations and divides are given the
// issue latency only.
//
//===----------------------------------------------------------------------===//

def PARISCP7100LCModel : SchedMachineModel {
  let IssueWidth = 2;
  let MicroOpBufferSize = 0;    // in-order
  let LoadLatency = 2;
  let MispredictPenalty = 3;
  let CompleteModel = 0;
}

let SchedModel = PARISCP7100LCModel in {

def P7100LC_I0    : ProcResource<1>;   // integer only
def P7100LC_I1    : ProcResource<1>;   // integer, memory and shifts
def P7100LC_F     : ProcResource<1>;
def P7100LC_FPMac : ProcResource<1>;
def P7100LC_Mem   : ProcResource<1>;

// Either pipeline can retire a plain ALU operation.
def P7100LC_IAny : ProcResGroup<[P7100LC_I0, P7100LC_I1]>;

def : WriteRes<WriteALU,    [P7100LC_IAny]>;
def : WriteRes<WriteBranch, [P7100LC_IAny]>;

// Shifts and memory are restricted to the second pipeline.
def : WriteRes<WriteShift, [P7100LC_I1]>;

def : WriteRes<WriteMilli, [P7100LC_IAny]> { let Latency = 20; }

def : WriteRes<WriteLoad,   [P7100LC_I1, P7100LC_Mem]> { let Latency = 2; }
def : WriteRes<WriteFPLoad, [P7100LC_I1, P7100LC_Mem]> { let Latency = 2; }

def : WriteRes<WriteBaseMod, []> {
  let NumMicroOps = 0;
}
def : WriteRes<WriteStore, [P7100LC_I1, P7100LC_Mem]> {
  let Latency = 2;
  let ReleaseAtCycles = [1, 2];
}
def : WriteRes<WriteFPStore, [P7100LC_I1, P7100LC_Mem]> {
  let Latency = 2;
  let ReleaseAtCycles = [1, 2];
}

def : WriteRes<WriteFPCmp,    [P7100LC_F, P7100LC_FPMac]> { let Latency = 2; }
def : WriteRes<WriteFPALU,    [P7100LC_F, P7100LC_FPMac]> { let Latency = 2; }
def : WriteRes<WriteFPMulSgl, [P7100LC_F, P7100LC_FPMac]> { let Latency = 2; }
def : WriteRes<WriteFPMulDbl, [P7100LC_F, P7100LC_FPMac]> { let Latency = 2; }

// Divide and square root lock the machine; only the issue cost is modelled.
def : WriteRes<WriteFPDivSgl,  [P7100LC_F]> { let Latency = 1; }
def : WriteRes<WriteFPDivDbl,  [P7100LC_F]> { let Latency = 1; }
def : WriteRes<WriteFPSqrtSgl, [P7100LC_F]> { let Latency = 1; }
def : WriteRes<WriteFPSqrtDbl, [P7100LC_F]> { let Latency = 1; }

} // SchedModel = PARISCP7100LCModel
