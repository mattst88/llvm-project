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
  // GR64 register pairs (64-bit inline asm operands) are copied one 32-bit
  // subregister at a time; there is no single-instruction pair move.
  if (PARISC::GR64RegClass.contains(DestReg, SrcReg)) {
    for (unsigned SubIdx : {sub_hi, sub_lo}) {
      Register DstSub = RI.getSubReg(DestReg, SubIdx);
      Register SrcSub = RI.getSubReg(SrcReg, SubIdx);
      BuildMI(MBB, MI, DL, get(PARISC::COPY_I32), DstSub)
          .addReg(SrcSub, getKillRegState(KillSrc));
    }
    return;
  }

  unsigned CopyOpc;
  if (PARISC::FPR32RegClass.contains(DestReg, SrcReg))
    CopyOpc = PARISC::FCPY_SGL;
  else if (PARISC::FPR64RegClass.contains(DestReg, SrcReg))
    CopyOpc = PARISC::FCPY_DBL;
  else
    CopyOpc = PARISC::COPY_I32;
  BuildMI(MBB, MI, DL, get(CopyOpc), DestReg)
      .addReg(SrcReg, getKillRegState(KillSrc));
}

void PARISCInstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI, Register SrcReg,
    bool isKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    MachineInstr::MIFlag Flags) const {
  DebugLoc DL;
  if (MBBI != MBB.end())
    DL = MBBI->getDebugLoc();
  // A GR64 pair goes through a pseudo that expandPostRAPseudo splits into two
  // word stores: the spiller needs one instruction to track the whole pair.
  if (PARISC::GR64RegClass.hasSubClassEq(RC)) {
    BuildMI(MBB, MBBI, DL, get(PARISC::STW_PAIR))
        .addReg(SrcReg, getKillRegState(isKill))
        .addFrameIndex(FrameIndex)
        .addImm(0)
        .setMIFlags(Flags);
    return;
  }
  unsigned StOpc;
  if (PARISC::FPR64RegClass.hasSubClassEq(RC))
    StOpc = PARISC::FSTDS;
  else if (PARISC::FPR32RegClass.hasSubClassEq(RC))
    StOpc = PARISC::FSTWS;
  else
    StOpc = PARISC::STW;
  BuildMI(MBB, MBBI, DL, get(StOpc))
      .addReg(SrcReg, getKillRegState(isKill))
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .setMIFlags(Flags);
}

bool PARISCInstrInfo::expandPostRAPseudo(MachineInstr &MI) const {
  bool IsStore = MI.getOpcode() == PARISC::STW_PAIR;
  if (!IsStore && MI.getOpcode() != PARISC::LDW_PAIR)
    return false;
  MachineBasicBlock &MBB = *MI.getParent();
  const DebugLoc &DL = MI.getDebugLoc();
  const MachineOperand &Pair = MI.getOperand(0);
  Register Base = MI.getOperand(1).getReg();
  int64_t Off = MI.getOperand(2).getImm();
  for (auto [SubIdx, Delta] : {std::pair<unsigned, int>{sub_hi, 0},
                               std::pair<unsigned, int>{sub_lo, 4}}) {
    Register Half = RI.getSubReg(Pair.getReg(), SubIdx);
    if (IsStore)
      BuildMI(MBB, MI, DL, get(PARISC::STW))
          .addReg(Half, getKillRegState(Pair.isKill()))
          .addReg(Base)
          .addImm(Off + Delta)
          .setMIFlags(MI.getFlags());
    else
      BuildMI(MBB, MI, DL, get(PARISC::LDW), Half)
          .addReg(Base)
          .addImm(Off + Delta)
          .setMIFlags(MI.getFlags());
  }
  MI.eraseFromParent();
  return true;
}

static bool isCOMB(unsigned Opc) {
  switch (Opc) {
  case PARISC::COMB_EQ:
  case PARISC::COMB_NE:
  case PARISC::COMB_LT:
  case PARISC::COMB_LE:
  case PARISC::COMB_ULT:
  case PARISC::COMB_ULE:
    return true;
  default:
    return false;
  }
}

bool PARISCInstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                    MachineBasicBlock *&TBB,
                                    MachineBasicBlock *&FBB,
                                    SmallVectorImpl<MachineOperand> &Cond,
                                    bool AllowModify) const {
  MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
  if (I == MBB.end())
    return false;

  unsigned LastOpc = I->getOpcode();

  // Conditional branch only: COMB r1, r2, target
  if (isCOMB(LastOpc)) {
    TBB = I->getOperand(2).getMBB();
    Cond.push_back(MachineOperand::CreateImm(LastOpc));
    Cond.push_back(I->getOperand(0));
    Cond.push_back(I->getOperand(1));
    return false;
  }

  if (LastOpc != PARISC::BRANCH)
    return true; // cannot analyze

  // Unconditional branch; look for a preceding conditional branch.
  TBB = I->getOperand(0).getMBB();
  if (I == MBB.begin())
    return false;

  --I;
  while (I->isDebugInstr()) {
    if (I == MBB.begin())
      return false;
    --I;
  }

  unsigned PrevOpc = I->getOpcode();
  if (!isCOMB(PrevOpc))
    return false; // just an unconditional branch

  // COMB cond, r1, r2, T  followed by  BRANCH F
  FBB = TBB;
  TBB = I->getOperand(2).getMBB();
  Cond.push_back(MachineOperand::CreateImm(PrevOpc));
  Cond.push_back(I->getOperand(0));
  Cond.push_back(I->getOperand(1));
  return false;
}

unsigned PARISCInstrInfo::removeBranch(MachineBasicBlock &MBB,
                                       int *BytesRemoved) const {
  assert(!BytesRemoved && "not counting bytes");
  MachineBasicBlock::iterator I = MBB.end();
  unsigned Count = 0;
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    unsigned Opc = I->getOpcode();
    if (Opc != PARISC::BRANCH && !isCOMB(Opc))
      break;
    I->eraseFromParent();
    I = MBB.end();
    ++Count;
  }
  return Count;
}

unsigned PARISCInstrInfo::insertBranch(
    MachineBasicBlock &MBB, MachineBasicBlock *TBB, MachineBasicBlock *FBB,
    ArrayRef<MachineOperand> Cond, const DebugLoc &DL, int *BytesAdded) const {
  assert(!BytesAdded && "not counting bytes");

  if (Cond.empty()) {
    assert(TBB && !FBB && "unconditional branch needs one target");
    BuildMI(&MBB, DL, get(PARISC::BRANCH)).addMBB(TBB);
    return 1;
  }

  unsigned Opc = Cond[0].getImm();
  BuildMI(&MBB, DL, get(Opc)).add(Cond[1]).add(Cond[2]).addMBB(TBB);
  if (!FBB)
    return 1;
  BuildMI(&MBB, DL, get(PARISC::BRANCH)).addMBB(FBB);
  return 2;
}

void PARISCInstrInfo::loadRegFromStackSlot(MachineBasicBlock &MBB,
                                           MachineBasicBlock::iterator MBBI,
                                           Register DestReg, int FrameIndex,
                                           const TargetRegisterClass *RC,
                                           Register VReg, unsigned SubReg,
                                           MachineInstr::MIFlag Flags) const {
  DebugLoc DL;
  if (MBBI != MBB.end())
    DL = MBBI->getDebugLoc();
  if (PARISC::GR64RegClass.hasSubClassEq(RC)) {
    BuildMI(MBB, MBBI, DL, get(PARISC::LDW_PAIR), DestReg)
        .addFrameIndex(FrameIndex)
        .addImm(0)
        .setMIFlags(Flags);
    return;
  }
  unsigned LdOpc;
  if (PARISC::FPR64RegClass.hasSubClassEq(RC))
    LdOpc = PARISC::FLDDS;
  else if (PARISC::FPR32RegClass.hasSubClassEq(RC))
    LdOpc = PARISC::FLDWS;
  else
    LdOpc = PARISC::LDW;
  BuildMI(MBB, MBBI, DL, get(LdOpc), DestReg)
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .setMIFlags(Flags);
}
