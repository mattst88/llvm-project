//===-- PARISCScheduleP8000.td - PA 8000 Scheduling --------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
//
//===----------------------------------------------------------------------===//
//
// The PA 8000 (PCX-U) and its descendants are four-way out-of-order designs:
// two memory and two non-memory operations issue and retire per cycle.  HP's
// guidance, which gcc/config/pa/pa.md follows, is to let the reorder buffer
// hide memory latency rather than schedule against it, so loads and stores are
// given no latency at all here.
//
// Branches consume both non-memory slots.  The floating-point units are fully
// pipelined apart from divide and square root.
//
//===----------------------------------------------------------------------===//

def PARISCP8000Model : SchedMachineModel {
  let IssueWidth = 4;
  let MicroOpBufferSize = 56;   // out-of-order: the PA 8000 reorder buffer
  let LoadLatency = 2;
  let MispredictPenalty = 5;
  let CompleteModel = 0;
}

let SchedModel = PARISCP8000Model in {

// Two memory and two non-memory issue slots.
def P8000_M0  : ProcResource<1>;
def P8000_M1  : ProcResource<1>;
def P8000_NM0 : ProcResource<1>;
def P8000_NM1 : ProcResource<1>;

def P8000_M  : ProcResGroup<[P8000_M0, P8000_M1]>;
def P8000_NM : ProcResGroup<[P8000_NM0, P8000_NM1]>;

// Only one store may retire per cycle.
def P8000_Store : ProcResource<1>;

def P8000_F0 : ProcResource<1>;
def P8000_F1 : ProcResource<1>;
def P8000_F  : ProcResGroup<[P8000_F0, P8000_F1]>;

def P8000_DivSqrt0 : ProcResource<1>;
def P8000_DivSqrt1 : ProcResource<1>;
def P8000_DivSqrt  : ProcResGroup<[P8000_DivSqrt0, P8000_DivSqrt1]>;

def : WriteRes<WriteALU,   [P8000_NM]>;
def : WriteRes<WriteShift, [P8000_NM]>;

// A branch takes both non-memory slots.
def : WriteRes<WriteBranch, [P8000_NM0, P8000_NM1]>;

// Millicode calls are branches too, and are far from free.
def : WriteRes<WriteMilli, [P8000_NM0, P8000_NM1]> { let Latency = 20; }

// The reorder buffer hides memory latency.
def : WriteRes<WriteLoad,   [P8000_M]> { let Latency = 0; }
def : WriteRes<WriteFPLoad, [P8000_M]> { let Latency = 0; }
def : WriteRes<WriteStore,   [P8000_M, P8000_Store]> { let Latency = 0; }
def : WriteRes<WriteFPStore, [P8000_M, P8000_Store]> { let Latency = 0; }

// Fully pipelined floating point, partially latency scheduled as GCC does.
def : WriteRes<WriteFPCmp,    [P8000_NM, P8000_F]> { let Latency = 1; }
def : WriteRes<WriteFPALU,    [P8000_NM, P8000_F]> { let Latency = 1; }
def : WriteRes<WriteFPMulSgl, [P8000_NM, P8000_F]> { let Latency = 1; }
def : WriteRes<WriteFPMulDbl, [P8000_NM, P8000_F]> { let Latency = 1; }

// Divide and square root are unpipelined and very long.  As in GCC, the unit
// is held for a bounded number of cycles rather than the full latency, to keep
// the model small.
def : WriteRes<WriteFPDivSgl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 17;
  let ReleaseAtCycles = [1, 6];
}
def : WriteRes<WriteFPSqrtSgl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 17;
  let ReleaseAtCycles = [1, 6];
}
def : WriteRes<WriteFPDivDbl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 31;
  let ReleaseAtCycles = [1, 6];
}
def : WriteRes<WriteFPSqrtDbl, [P8000_NM, P8000_DivSqrt]> {
  let Latency = 31;
  let ReleaseAtCycles = [1, 6];
}

} // SchedModel = PARISCP8000Model
