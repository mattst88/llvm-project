//===-- PARISCInstrInfo.cpp - PARISC Instruction Information --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCInstrInfo.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/RegisterScavenging.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"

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
  else if (PARISC::GPRC64RegClass.hasSubClassEq(RC))
    StOpc = PARISC::STD; // wide-mode 64-bit GPR spill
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
  case PARISC::COMB_GE:
  case PARISC::COMB_GT:
  case PARISC::COMB_UGE:
  case PARISC::COMB_UGT:
  // Wide-mode doubleword compare-branch (same operand layout: r1, r2, target).
  case PARISC::CMPB_D_EQ:
  case PARISC::CMPB_D_NE:
  case PARISC::CMPB_D_LT:
  case PARISC::CMPB_D_LE:
  case PARISC::CMPB_D_ULT:
  case PARISC::CMPB_D_ULE:
  case PARISC::CMPB_D_GE:
  case PARISC::CMPB_D_GT:
  case PARISC::CMPB_D_UGE:
  case PARISC::CMPB_D_UGT:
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
  if (!isCOMB(PrevOpc)) {
    // A filled conditional branch is a bundle, which cannot be analyzed.
    if (I->isTerminator())
      return true;
    return false; // just an unconditional branch
  }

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
  if (BytesRemoved)
    *BytesRemoved = 0;
  MachineBasicBlock::iterator I = MBB.end();
  unsigned Count = 0;
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    unsigned Opc = I->getOpcode();
    if (Opc != PARISC::BRANCH && !isCOMB(Opc))
      break;
    if (BytesRemoved)
      *BytesRemoved += getInstSizeInBytes(*I);
    I->eraseFromParent();
    I = MBB.end();
    ++Count;
  }
  return Count;
}

unsigned PARISCInstrInfo::insertBranch(
    MachineBasicBlock &MBB, MachineBasicBlock *TBB, MachineBasicBlock *FBB,
    ArrayRef<MachineOperand> Cond, const DebugLoc &DL, int *BytesAdded) const {
  if (BytesAdded)
    *BytesAdded = 0;

  if (Cond.empty()) {
    assert(TBB && !FBB && "unconditional branch needs one target");
    MachineInstr &MI = *BuildMI(&MBB, DL, get(PARISC::BRANCH)).addMBB(TBB);
    if (BytesAdded)
      *BytesAdded += getInstSizeInBytes(MI);
    return 1;
  }

  unsigned Opc = Cond[0].getImm();
  MachineInstr &CondMI =
      *BuildMI(&MBB, DL, get(Opc)).add(Cond[1]).add(Cond[2]).addMBB(TBB);
  if (BytesAdded)
    *BytesAdded += getInstSizeInBytes(CondMI);
  if (!FBB)
    return 1;
  MachineInstr &MI = *BuildMI(&MBB, DL, get(PARISC::BRANCH)).addMBB(FBB);
  if (BytesAdded)
    *BytesAdded += getInstSizeInBytes(MI);
  return 2;
}

bool PARISCInstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  assert(Cond.size() == 3 && "Invalid PA-RISC branch condition!");
  unsigned Opc = Cond[0].getImm();
  unsigned Rev;
  switch (Opc) {
  case PARISC::COMB_EQ:
    Rev = PARISC::COMB_NE;
    break;
  case PARISC::COMB_NE:
    Rev = PARISC::COMB_EQ;
    break;
  case PARISC::COMB_LT:
    Rev = PARISC::COMB_GE;
    break;
  case PARISC::COMB_GE:
    Rev = PARISC::COMB_LT;
    break;
  case PARISC::COMB_LE:
    Rev = PARISC::COMB_GT;
    break;
  case PARISC::COMB_GT:
    Rev = PARISC::COMB_LE;
    break;
  case PARISC::COMB_ULT:
    Rev = PARISC::COMB_UGE;
    break;
  case PARISC::COMB_UGE:
    Rev = PARISC::COMB_ULT;
    break;
  case PARISC::COMB_ULE:
    Rev = PARISC::COMB_UGT;
    break;
  case PARISC::COMB_UGT:
    Rev = PARISC::COMB_ULE;
    break;
  case PARISC::CMPB_D_EQ:
    Rev = PARISC::CMPB_D_NE;
    break;
  case PARISC::CMPB_D_NE:
    Rev = PARISC::CMPB_D_EQ;
    break;
  case PARISC::CMPB_D_LT:
    Rev = PARISC::CMPB_D_GE;
    break;
  case PARISC::CMPB_D_GE:
    Rev = PARISC::CMPB_D_LT;
    break;
  case PARISC::CMPB_D_LE:
    Rev = PARISC::CMPB_D_GT;
    break;
  case PARISC::CMPB_D_GT:
    Rev = PARISC::CMPB_D_LE;
    break;
  case PARISC::CMPB_D_ULT:
    Rev = PARISC::CMPB_D_UGE;
    break;
  case PARISC::CMPB_D_UGE:
    Rev = PARISC::CMPB_D_ULT;
    break;
  case PARISC::CMPB_D_ULE:
    Rev = PARISC::CMPB_D_UGT;
    break;
  case PARISC::CMPB_D_UGT:
    Rev = PARISC::CMPB_D_ULE;
    break;
  default:
    return true;
  }
  Cond[0].setImm(Rev);
  return false;
}

unsigned PARISCInstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  // A branch bundled with the instruction that fills its delay slot: each
  // instruction's own size, without the NOP the branch would otherwise carry.
  if (MI.isBundle()) {
    unsigned Size = 0;
    for (auto I = std::next(MI.getIterator());
         I != MI.getParent()->instr_end() && I->isInsideBundle(); ++I)
      Size += getInstSizeInBytes(*I) -
              (I->isCall() || (I->isBranch() && !I->isBarrier()) ? 4 : 0);
    return Size;
  }
  switch (MI.getOpcode()) {
  // Pseudos expanded to multiple machine instructions in the AsmPrinter.
  case PARISC::PARISC_FSETCC32:
  case PARISC::PARISC_FSETCC64:
    return 16; // ldo; fcmp; ftest; ldo
  case PARISC::LOAD_FUNC_PLABEL:
  case PARISC::LOAD_FUNC_PLABEL64:
    return 12; // addil; ldw/ldd; ldw/ldd
  case PARISC::LOAD_DATA_GOT:
  case PARISC::LOAD_DATA_GOT64:
    return 8; // addil; ldw/ldd
  case PARISC::LOAD_TLS_IE:
  case PARISC::LOAD_TLS_GD:
  case PARISC::LOAD_TLS_LDM:
    return 8; // addil; ldw/ldo
  case PARISC::CALL_LONG:
    return 16; // ldil; ldo; bve,l; nop
  case PARISC::LONG_BRANCH:
    return 16; // bl; addil; ldo; bv,n
  case PARISC::CALLR_LONG:
    return 12; // ldd; bve,l; nop
  case PARISC::MILLICALL_LONG:
    // mfia; addil; ldo; bve,l; nop when position-independent.
    return MI.getMF()->getTarget().isPositionIndependent() ? 20 : 16;
  case TargetOpcode::INLINEASM:
  case TargetOpcode::INLINEASM_BR: {
    const MachineFunction &MF = *MI.getParent()->getParent();
    return getInlineAsmLength(MI.getOperand(0).getSymbolName(),
                              MF.getTarget().getMCAsmInfo());
  }
  default:
    break;
  }
  // Calls and conditional (non-barrier) branches carry a NOP delay slot.
  if (MI.isCall() || (MI.isBranch() && !MI.isBarrier()))
    return 8;
  if (MI.isPseudo())
    return 0;
  return 4;
}

bool PARISCInstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                            int64_t BrOffset) const {
  switch (BranchOpc) {
  case PARISC::BRANCH:
    // b,n has a 17-bit word displacement (+/-256 KiB).  Keep a small margin.
    return BrOffset >= -(1 << 18) + 8 && BrOffset <= (1 << 18) - 8;
  case PARISC::FTESTBR:
    // The b,n is one instruction into the pseudo.
    return BrOffset >= -(1 << 18) + 16 && BrOffset <= (1 << 18) - 16;
  default:
    // comb has a 12-bit word displacement (+/-8 KiB).  Keep a small margin.
    return BrOffset >= -(1 << 13) + 8 && BrOffset <= (1 << 13) - 8;
  }
}

MachineBasicBlock *
PARISCInstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  // For comb the target is operand 2; for an unconditional branch, operand 0.
  return MI.getOperand(MI.getNumExplicitOperands() - 1).getMBB();
}

void PARISCInstrInfo::insertIndirectBranch(MachineBasicBlock &MBB,
                                           MachineBasicBlock &NewDestBB,
                                           MachineBasicBlock &RestoreBB,
                                           const DebugLoc &DL, int64_t BrOffset,
                                           RegScavenger *RS) const {
  // Used only when even a long b,n cannot reach (function > 256 KiB).
  BuildMI(&MBB, DL, get(PARISC::LONG_BRANCH)).addMBB(&NewDestBB);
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
  else if (PARISC::GPRC64RegClass.hasSubClassEq(RC))
    LdOpc = PARISC::LDD; // wide-mode 64-bit GPR reload
  else
    LdOpc = PARISC::LDW;
  BuildMI(MBB, MBBI, DL, get(LdOpc), DestReg)
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .setMIFlags(Flags);
}

std::pair<unsigned, unsigned>
PARISCInstrInfo::decomposeMachineOperandsTargetFlags(unsigned TF) const {
  // Every PA-RISC operand flag is a direct flag; there are no bitmask flags.
  return {TF, 0u};
}

ArrayRef<std::pair<unsigned, const char *>>
PARISCInstrInfo::getSerializableDirectMachineOperandTargetFlags() const {
  using namespace PARISCMO;
  static const std::pair<unsigned, const char *> Flags[] = {
      {MO_HI, "hi"},
      {MO_LO, "lo"},
      {MO_TLS_LE_HI, "tls-le-hi"},
      {MO_TLS_LE_LO, "tls-le-lo"},
      {MO_PLABEL_HI, "plabel-hi"},
      {MO_PLABEL_LO, "plabel-lo"},
      {MO_TLS_LDO_HI, "tls-ldo-hi"},
      {MO_TLS_LDO_LO, "tls-ldo-lo"}};
  return Flags;
}
