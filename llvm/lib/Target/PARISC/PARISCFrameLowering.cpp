//===-- PARISCFrameLowering.cpp - PARISC Frame Lowering -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCFrameLowering.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

// PA-RISC stack grows upward (toward higher addresses).  The stack pointer
// starts at the bottom of the frame and grows toward higher addresses as
// the function allocates space.  The frame is allocated by adding to %sp.
//
// LocalAreaOffset=0 means the first local variable sits at offset 0 from
// the incoming SP (the bottom of the frame); there is no fixed "frame
// marker" offset baked in here -- that comes in a later revision.
PARISCFrameLowering::PARISCFrameLowering(const PARISCSubtarget &STI)
    : TargetFrameLowering(StackGrowsUp, Align(8), /*LocalAreaOffset=*/0,
                          Align(64)) {}

void PARISCFrameLowering::emitPrologue(MachineFunction &MF,
                                       MachineBasicBlock &MBB) const {
  report_fatal_error("PARISC emitPrologue not yet implemented");
}

void PARISCFrameLowering::emitEpilogue(MachineFunction &MF,
                                       MachineBasicBlock &MBB) const {
  report_fatal_error("PARISC emitEpilogue not yet implemented");
}

MachineBasicBlock::iterator PARISCFrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  return MBB.erase(I);
}

bool PARISCFrameLowering::hasFPImpl(const MachineFunction &MF) const {
  return MF.getFrameInfo().hasVarSizedObjects();
}
