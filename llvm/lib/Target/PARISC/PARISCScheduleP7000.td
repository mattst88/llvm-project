//===-- PARISCScheduleP7000.td - PA 7000 Scheduling --------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
//
//===----------------------------------------------------------------------===//
//
// The PA 7000 (PCX-S) is a single-issue in-order design with separate
// floating-point add and multiply units, neither of which is pipelined for
// divide or square root.  Latencies follow the "pa700" automaton in
// gcc/config/pa/pa.md.
//
//===----------------------------------------------------------------------===//

def PARISCP7000Model : SchedMachineModel {
  let IssueWidth = 1;
  let MicroOpBufferSize = 0;    // in-order
  let LoadLatency = 2;
  let MispredictPenalty = 3;
  let CompleteModel = 0;
}

let SchedModel = PARISCP7000Model in {

def P7000_I     : ProcResource<1>;   // the single integer pipeline
def P7000_Mem   : ProcResource<1>;
def P7000_FPALU : ProcResource<1>;
def P7000_FPMpy : ProcResource<1>;

def : WriteRes<WriteALU,    [P7000_I]>;
def : WriteRes<WriteShift,  [P7000_I]>;
def : WriteRes<WriteBranch, [P7000_I]>;

// Millicode is an out-of-line call; the latency is a placeholder large enough
// to discourage scheduling dependent work right behind it.
def : WriteRes<WriteMilli, [P7000_I]> { let Latency = 20; }

def : WriteRes<WriteLoad,   [P7000_Mem]> { let Latency = 2; }
def : WriteRes<WriteFPLoad, [P7000_Mem]> { let Latency = 2; }

// Stores occupy the memory unit for three cycles.
def : WriteRes<WriteBaseMod, []> {
  let NumMicroOps = 0;
}
def : WriteRes<WriteStore, [P7000_Mem]> {
  let Latency = 3;
  let ReleaseAtCycles = [3];
}
def : WriteRes<WriteFPStore, [P7000_Mem]> {
  let Latency = 3;
  let ReleaseAtCycles = [3];
}

def : WriteRes<WriteFPCmp, [P7000_FPALU]> {
  let Latency = 4;
  let ReleaseAtCycles = [2];
}
def : WriteRes<WriteFPALU, [P7000_FPALU]> {
  let Latency = 3;
  let ReleaseAtCycles = [2];
}

def : WriteRes<WriteFPMulSgl, [P7000_FPMpy]> {
  let Latency = 3;
  let ReleaseAtCycles = [2];
}
def : WriteRes<WriteFPMulDbl, [P7000_FPMpy]> {
  let Latency = 3;
  let ReleaseAtCycles = [2];
}

// Divide and square root are unpipelined and hold the multiply unit for their
// whole latency.
def : WriteRes<WriteFPDivSgl, [P7000_FPMpy]> {
  let Latency = 10;
  let ReleaseAtCycles = [10];
}
def : WriteRes<WriteFPDivDbl, [P7000_FPMpy]> {
  let Latency = 12;
  let ReleaseAtCycles = [12];
}
def : WriteRes<WriteFPSqrtSgl, [P7000_FPMpy]> {
  let Latency = 14;
  let ReleaseAtCycles = [14];
}
def : WriteRes<WriteFPSqrtDbl, [P7000_FPMpy]> {
  let Latency = 18;
  let ReleaseAtCycles = [18];
}

} // SchedModel = PARISCP7000Model
