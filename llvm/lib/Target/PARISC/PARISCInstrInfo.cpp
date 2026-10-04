//===-- PARISCInstrInfo.cpp - PARISC Instruction Information --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCInstrInfo.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/Support/ErrorHandling.h"

#define GET_INSTRINFO_CTOR_DTOR
#include "PARISCGenInstrInfo.inc"

using namespace llvm;

PARISCInstrInfo::PARISCInstrInfo(const PARISCSubtarget &STI)
    : PARISCGenInstrInfo(STI, RI, PARISC::ADJCALLSTACKDOWN,
                         PARISC::ADJCALLSTACKUP),
      RI(STI.isWide()) {}

void PARISCInstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                  MachineBasicBlock::iterator MI,
                                  const DebugLoc &DL, Register DestReg,
                                  Register SrcReg, bool KillSrc,
                                  bool RenamableDest, bool RenamableSrc) const {
  report_fatal_error("PARISC copyPhysReg not yet implemented");
}

void PARISCInstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI, Register SrcReg,
    bool isKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    MachineInstr::MIFlag Flags) const {
  report_fatal_error("PARISC storeRegToStackSlot not yet implemented");
}

void PARISCInstrInfo::loadRegFromStackSlot(MachineBasicBlock &MBB,
                                           MachineBasicBlock::iterator MBBI,
                                           Register DestReg, int FrameIndex,
                                           const TargetRegisterClass *RC,
                                           Register VReg, unsigned SubReg,
                                           MachineInstr::MIFlag Flags) const {
  report_fatal_error("PARISC loadRegFromStackSlot not yet implemented");
}
