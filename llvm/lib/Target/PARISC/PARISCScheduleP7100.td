//===-- PARISCScheduleP7100.td - PA 7100 Scheduling --------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
//
//===----------------------------------------------------------------------===//
//
// The PA 7100 (PCX-T) issues one integer and one floating-point instruction
// per cycle.  The floating-point multiply-accumulate unit is pipelined; the
// divide/square root unit is not and blocks for the whole operation.
// Latencies follow the "pa7100" automaton in gcc/config/pa/pa.md.
//
//===----------------------------------------------------------------------===//

def PARISCP7100Model : SchedMachineModel {
  let IssueWidth = 2;           // one integer plus one floating-point
  let MicroOpBufferSize = 0;    // in-order
  let LoadLatency = 2;
  let MispredictPenalty = 3;
  let CompleteModel = 0;
}

let SchedModel = PARISCP7100Model in {

def P7100_I        : ProcResource<1>;
def P7100_Mem      : ProcResource<1>;
def P7100_F        : ProcResource<1>;
def P7100_FPMac    : ProcResource<1>;
def P7100_FPDivSqrt: ProcResource<1>;

def : WriteRes<WriteALU,    [P7100_I]>;
def : WriteRes<WriteShift,  [P7100_I]>;
def : WriteRes<WriteBranch, [P7100_I]>;

def : WriteRes<WriteMilli, [P7100_I]> { let Latency = 20; }

def : WriteRes<WriteLoad,   [P7100_I, P7100_Mem]> { let Latency = 2; }
def : WriteRes<WriteFPLoad, [P7100_I, P7100_Mem]> { let Latency = 2; }

// A store keeps the memory unit an extra cycle beyond issue.
def : WriteRes<WriteBaseMod, []> {
  let NumMicroOps = 0;
}
def : WriteRes<WriteStore, [P7100_I, P7100_Mem]> {
  let Latency = 2;
  let ReleaseAtCycles = [1, 2];
}
def : WriteRes<WriteFPStore, [P7100_I, P7100_Mem]> {
  let Latency = 2;
  let ReleaseAtCycles = [1, 2];
}

// Compare, add and multiply all run through the pipelined MAC unit.
def : WriteRes<WriteFPCmp,    [P7100_F, P7100_FPMac]> { let Latency = 2; }
def : WriteRes<WriteFPALU,    [P7100_F, P7100_FPMac]> { let Latency = 2; }
def : WriteRes<WriteFPMulSgl, [P7100_F, P7100_FPMac]> { let Latency = 2; }
def : WriteRes<WriteFPMulDbl, [P7100_F, P7100_FPMac]> { let Latency = 2; }

// Divide and square root hold the unpipelined unit for their full latency.
def : WriteRes<WriteFPDivSgl, [P7100_F, P7100_FPDivSqrt]> {
  let Latency = 8;
  let ReleaseAtCycles = [1, 8];
}
def : WriteRes<WriteFPSqrtSgl, [P7100_F, P7100_FPDivSqrt]> {
  let Latency = 8;
  let ReleaseAtCycles = [1, 8];
}
def : WriteRes<WriteFPDivDbl, [P7100_F, P7100_FPDivSqrt]> {
  let Latency = 15;
  let ReleaseAtCycles = [1, 15];
}
def : WriteRes<WriteFPSqrtDbl, [P7100_F, P7100_FPDivSqrt]> {
  let Latency = 15;
  let ReleaseAtCycles = [1, 15];
}

} // SchedModel = PARISCP7100Model
