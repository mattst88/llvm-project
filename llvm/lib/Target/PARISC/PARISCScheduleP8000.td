//===-- PARISCScheduleP8000.td - PA 8000 Scheduling --------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
//
//===----------------------------------------------------------------------===//
//
// The PA 8000 (PCX-U) and its descendants are four-way out-of-order designs.
// The numbers here are measured on a PA-8900 by pa8probe and paperf, which also
// reproduce every latency the PA-8000 papers state.  Each cycle launches two
// operations from the ALU queue, floating point and branches among them, and
// two from the memory queue, one to each D-cache bank and at most one store.
// gcc/config/pa/pa.md schedules with shorter latencies and no memory latency,
// following HP's advice to let the reorder buffer hide it; it still pays to put
// a load's consumer behind it where the queue would otherwise fill.
//
//===----------------------------------------------------------------------===//

def PARISCP8000Model : SchedMachineModel {
  let IssueWidth = 4;
  let MicroOpBufferSize = 56;   // out-of-order: the PA 8000 reorder buffer
  let LoadLatency = 3;
  let MispredictPenalty = 9;
  let CompleteModel = 0;
}

let SchedModel = PARISCP8000Model in {

// Two launches from each queue.  Which bank a load takes is its address, which
// the scheduler does not know.
def P8000_M0  : ProcResource<1>;
def P8000_M1  : ProcResource<1>;
def P8000_NM0 : ProcResource<1>;
def P8000_NM1 : ProcResource<1>;

def P8000_M  : ProcResGroup<[P8000_M0, P8000_M1]>;
def P8000_NM : ProcResGroup<[P8000_NM0, P8000_NM1]>;

// Only one store launches a cycle, whatever its bank.
def P8000_Store : ProcResource<1>;

// Unpipelined, and each takes one polarity; PARISCDivPolarity sees to that.
def P8000_DivSqrt0 : ProcResource<1>;
def P8000_DivSqrt1 : ProcResource<1>;
def P8000_DivSqrt  : ProcResGroup<[P8000_DivSqrt0, P8000_DivSqrt1]>;

def : WriteRes<WriteALU,    [P8000_NM]>;
def : WriteRes<WriteShift,  [P8000_NM]>;
def : WriteRes<WriteBranch, [P8000_NM]>;

// $$mulI and $$divU take 20 to 40 cycles, $$remI a hundred.
def : WriteRes<WriteMilli, [P8000_NM]> { let Latency = 30; }

def : WriteRes<WriteLoad,    [P8000_M]> { let Latency = 3; }
def : WriteRes<WriteFPLoad,  [P8000_M]> { let Latency = 3; }
def : WriteRes<WriteBaseMod, []> {
  let NumMicroOps = 0;
}
def : WriteRes<WriteStore,   [P8000_M, P8000_Store]>;
def : WriteRes<WriteFPStore, [P8000_M, P8000_Store]>;

// The FMACs are fully pipelined and share the ALU queue's launches.
def : WriteRes<WriteFPCmp,    [P8000_NM]> { let Latency = 3; }
def : WriteRes<WriteFPALU,    [P8000_NM]> { let Latency = 3; }
def : WriteRes<WriteFPMulSgl, [P8000_NM]> { let Latency = 3; }
def : WriteRes<WriteFPMulDbl, [P8000_NM]> { let Latency = 3; }

def : WriteRes<WriteFPDivSgl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 18;
  let ReleaseAtCycles = [1, 17];
}
def : WriteRes<WriteFPSqrtSgl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 18;
  let ReleaseAtCycles = [1, 17];
}
def : WriteRes<WriteFPDivDbl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 32;
  let ReleaseAtCycles = [1, 31];
}
def : WriteRes<WriteFPSqrtDbl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 32;
  let ReleaseAtCycles = [1, 31];
}

} // SchedModel = PARISCP8000Model
