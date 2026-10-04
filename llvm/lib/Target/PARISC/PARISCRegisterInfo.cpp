//===-- PARISCRegisterInfo.cpp - PARISC Register Information --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCRegisterInfo.h"
#include "PARISC.h"
#include "PARISCFrameLowering.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/Support/ErrorHandling.h"

#define GET_REGINFO_TARGET_DESC
#include "PARISCGenRegisterInfo.inc"

using namespace llvm;

PARISCRegisterInfo::PARISCRegisterInfo(bool IsWide)
    : PARISCGenRegisterInfo(/*RA=*/PARISC::R2), IsWide(IsWide) {}

const TargetRegisterClass *
PARISCRegisterInfo::getMinimalPhysRegClass(MCRegister Reg) const {
  // In narrow mode keep GPRs in the 32-bit class so callee-saved spill slots
  // and reg-reg copies stay 4 bytes; GPRC64 is a wide-mode-only refinement.
  if (!IsWide && PARISC::GPRCRegClass.contains(Reg))
    return &PARISC::GPRCRegClass;
  return PARISCGenRegisterInfo::getMinimalPhysRegClass(Reg);
}

const MCPhysReg *
PARISCRegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  return CSR_PARISC_SaveList;
}

const uint32_t *
PARISCRegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                         CallingConv::ID) const {
  return CSR_PARISC_Call_RegMask;
}

BitVector PARISCRegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  // r0 is always zero.
  Reserved.set(PARISC::R0);
  // r1 is used by ADDIL (immediate scratch).
  Reserved.set(PARISC::R1);
  // r2 is the return pointer.
  Reserved.set(PARISC::R2);
  // r27 is the data pointer (GOT pointer).
  Reserved.set(PARISC::R27);
  // r30 is the stack pointer.
  Reserved.set(PARISC::R30);
  // r31 is the millicode return pointer.
  Reserved.set(PARISC::R31);
  for (MCRegister Reg :
       {PARISC::FR0R, PARISC::FR1R, PARISC::FR2R, PARISC::FR3R})
    markSuperRegs(Reserved, Reg);
  const TargetFrameLowering *TFI = MF.getSubtarget().getFrameLowering();
  if (TFI->hasFP(MF))
    Reserved.set(PARISC::R3);
  return Reserved;
}

bool PARISCRegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator MI,
                                             int SPAdj, unsigned FIOperandNum,
                                             RegScavenger *RS) const {
  report_fatal_error("PARISC eliminateFrameIndex not yet implemented");
}

Register PARISCRegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  const TargetFrameLowering *TFI = MF.getSubtarget().getFrameLowering();
  return TFI->hasFP(MF) ? PARISC::R3 : PARISC::R30;
}
