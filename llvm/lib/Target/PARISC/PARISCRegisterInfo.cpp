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
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"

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

bool PARISCRegisterInfo::hasReservedSpillSlot(const MachineFunction &MF,
                                              Register Reg,
                                              int &FrameIdx) const {
  // %r2 has a slot in the caller's frame marker, which the ABI keeps for it
  // whether or not this function makes calls.  Millicode branches (a divide)
  // clobber %r2 without being calls.
  MachineFrameInfo &MFI = const_cast<MachineFunction &>(MF).getFrameInfo();
  if (Reg != PARISC::R2)
    return false;
  FrameIdx = IsWide ? MFI.CreateFixedSpillStackObject(8, -16)
                    : MFI.CreateFixedSpillStackObject(4, -20);
  return true;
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
  // fr0 is the floating-point status register and fr1-fr3 are the floating-
  // point exception registers; none of them hold data.  Reserve all four (and
  // their 32-bit halves) so the allocator never uses them.  This also
  // keeps them out of debug info, which matters because -- following GCC --
  // they are the only registers with no DWARF number.
  for (MCRegister Reg : {PARISC::FR0, PARISC::FR1, PARISC::FR2, PARISC::FR3})
    Reserved.set(Reg);
  for (MCRegister Reg :
       {PARISC::FR0L, PARISC::FR1L, PARISC::FR2L, PARISC::FR3L})
    Reserved.set(Reg);
  for (MCRegister Reg :
       {PARISC::FR0R, PARISC::FR1R, PARISC::FR2R, PARISC::FR3R})
    markSuperRegs(Reserved, Reg);
  const TargetFrameLowering *TFI = MF.getSubtarget().getFrameLowering();
  if (TFI->hasFP(MF))
    Reserved.set(PARISC::R3);
  return Reserved;
}

bool PARISCRegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                             int SPAdj, unsigned FIOperandNum,
                                             RegScavenger *RS) const {
  MachineInstr &MI = *II;
  MachineFunction &MF = *MI.getMF();
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();

  int FI = MI.getOperand(FIOperandNum).getIndex();

  // Frame object offset from the incoming SP (bottom of frame for
  // StackGrowsUp).
  int64_t FIOffset = MFI.getObjectOffset(FI);
  // After prologue, SP = incoming_SP + StackSize.
  // To access object at incoming_SP + FIOffset from current SP:
  //   addr = current_SP + (FIOffset - StackSize)
  int64_t Offset = FIOffset - (int64_t)MFI.getStackSize() +
                   MI.getOperand(FIOperandNum + 1).getImm() + SPAdj;

  MI.getOperand(FIOperandNum).ChangeToRegister(PARISC::R30, false);
  MI.getOperand(FIOperandNum + 1).ChangeToImmediate(Offset);
  return false;
}

Register PARISCRegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  const TargetFrameLowering *TFI = MF.getSubtarget().getFrameLowering();
  return TFI->hasFP(MF) ? PARISC::R3 : PARISC::R30;
}
