//===-- PARISCInstrInfo.cpp - PARISC Instruction Information --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCInstrInfo.h"
#include "llvm/CodeGen/MachineLoopInfo.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "llvm/BinaryFormat/Dwarf.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/RegisterScavenging.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCInstBuilder.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"

#define GET_INSTRINFO_CTOR_DTOR
#include "PARISCGenInstrInfo.inc"

using namespace llvm;

void PARISCInstrInfo::useExecutableDLTBase(MachineInstr &MI) {
  const MachineFunction &MF = *MI.getMF();
  if (MF.getSubtarget<PARISCSubtarget>().isWide() ||
      MF.getTarget().isPositionIndependent())
    return;
  switch (MI.getOpcode()) {
  case PARISC::LOAD_FUNC_PLABEL:
  case PARISC::LOAD_DATA_GOT:
  case PARISC::LOAD_TLS_IE:
  case PARISC::LOAD_TLS_GD:
  case PARISC::LOAD_TLS_LDM:
    for (MachineOperand &MO : MI.implicit_operands())
      if (MO.isReg() && MO.isUse() && MO.getReg() == PARISC::R19)
        MO.setReg(PARISC::R27);
    break;
  default:
    break;
  }
}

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

  // There is no instruction that moves between the general and the
  // floating-point registers.  Falling through to the integer copy below would
  // print an operand gas rejects and encode a different register.
  auto IsFPR = [](Register R) {
    return PARISC::FPR32RegClass.contains(R) ||
           PARISC::FPR64RegClass.contains(R);
  };
  if (IsFPR(DestReg) != IsFPR(SrcReg))
    reportFatalInternalError(
        "cannot copy between a general and a floating-point register");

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

// The two hooks below match what storeRegToStackSlot and loadRegFromStackSlot
// build.  The spiller and StackSlotColoring find redundant spills through them.
static Register isStackSlotAccess(const MachineInstr &MI, int &FrameIndex) {
  if (MI.getOperand(1).isFI() && MI.getOperand(2).isImm() &&
      MI.getOperand(2).getImm() == 0) {
    FrameIndex = MI.getOperand(1).getIndex();
    return MI.getOperand(0).getReg();
  }
  return Register();
}

Register PARISCInstrInfo::isLoadFromStackSlot(const MachineInstr &MI,
                                              int &FrameIndex) const {
  switch (MI.getOpcode()) {
  case PARISC::LDW:
  case PARISC::LDD:
  case PARISC::FLDW:
  case PARISC::FLDWS:
  case PARISC::FLDDS:
  case PARISC::LDW_PAIR:
    return isStackSlotAccess(MI, FrameIndex);
  default:
    return Register();
  }
}

Register PARISCInstrInfo::isStoreToStackSlot(const MachineInstr &MI,
                                             int &FrameIndex) const {
  switch (MI.getOpcode()) {
  case PARISC::STW:
  case PARISC::STD:
  case PARISC::FSTW:
  case PARISC::FSTWS:
  case PARISC::FSTDS:
  case PARISC::STW_PAIR:
    return isStackSlotAccess(MI, FrameIndex);
  default:
    return Register();
  }
}

static MachineMemOperand *getStackSlotMMO(MachineBasicBlock &MBB, int FrameIndex,
                                          MachineMemOperand::Flags Flags) {
  MachineFunction &MF = *MBB.getParent();
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MF.getMachineMemOperand(
      MachinePointerInfo::getFixedStack(MF, FrameIndex), Flags,
      MFI.getObjectSize(FrameIndex), MFI.getObjectAlign(FrameIndex));
}

void PARISCInstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI, Register SrcReg,
    bool isKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    MachineInstr::MIFlag Flags) const {
  DebugLoc DL;
  if (MBBI != MBB.end())
    DL = MBBI->getDebugLoc();
  MachineMemOperand *MMO =
      getStackSlotMMO(MBB, FrameIndex, MachineMemOperand::MOStore);
  // A GR64 pair goes through a pseudo that expandPostRAPseudo splits into two
  // word stores: the spiller needs one instruction to track the whole pair.
  if (PARISC::GR64RegClass.hasSubClassEq(RC)) {
    BuildMI(MBB, MBBI, DL, get(PARISC::STW_PAIR))
        .addReg(SrcReg, getKillRegState(isKill))
        .addFrameIndex(FrameIndex)
        .addImm(0)
        .addMemOperand(MMO)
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
      .addMemOperand(MMO)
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
  MachineFunction &MF = *MBB.getParent();
  for (auto [SubIdx, Delta] : {std::pair<unsigned, int>{sub_hi, 0},
                               std::pair<unsigned, int>{sub_lo, 4}}) {
    Register Half = RI.getSubReg(Pair.getReg(), SubIdx);
    MachineInstrBuilder MIB =
        IsStore ? BuildMI(MBB, MI, DL, get(PARISC::STW))
                      .addReg(Half, getKillRegState(Pair.isKill()))
                : BuildMI(MBB, MI, DL, get(PARISC::LDW), Half);
    MIB.addReg(Base).addImm(Off + Delta).setMIFlags(MI.getFlags());
    if (MI.hasOneMemOperand())
      MIB.addMemOperand(
          MF.getMachineMemOperand(*MI.memoperands_begin(), Delta, LLT::scalar(32)));
  }
  MI.eraseFromParent();
  return true;
}

bool PARISC::hasDelaySlot(const MachineInstr &MI) {
  // The far calls fill their own slots, but for the PA2.0 calls that end in
  // bve,l: the slot after it is a nop the delay-slot filler may replace.
  if (isFarCall(MI.getOpcode()))
    return hasFreeFarCallSlot(MI);
  return MI.isCall() || (MI.isBranch() && !MI.isBarrier()) ||
         MI.getOpcode() == PARISC::BL_MILLI_DIV ||
         MI.getOpcode() == PARISC::BL_MILLI_DIV_W ||
         MI.getOpcode() == PARISC::BL_MILLI_DIV_LONG;
}

bool PARISC::hasFreeFarCallSlot(const MachineInstr &MI) {
  return (MI.getOpcode() == PARISC::FAR_CALL ||
          MI.getOpcode() == PARISC::FAR_DYNCALL) &&
         MI.getMF()->getSubtarget<PARISCSubtarget>().hasPA20();
}

bool PARISC::isFarCall(unsigned Opc) {
  switch (Opc) {
  case PARISC::FAR_CALL:
  case PARISC::FAR_DYNCALL:
  case PARISC::FAR_MILLICALL:
  case PARISC::FAR_MILLI_DIV:
  case PARISC::FAR_TAIL_CALL:
  case PARISC::TAIL_CALL_INDIRECT:
  case PARISC::TAIL_CALL_INDIRECT_CODE:
    return true;
  default:
    return false;
  }
}

bool PARISC::isFarCallRelative(const MachineInstr &MI) {
  const MachineOperand &MO = MI.getOperand(0);
  return MO.isGlobal() && MO.getGlobal()->isDSOLocal() &&
         !MO.getGlobal()->isDeclarationForLinker();
}

unsigned PARISC::getFarCallSize(const MachineInstr &MI) {
  bool Tail = MI.getOpcode() == PARISC::FAR_TAIL_CALL;
  // bl; addil; ldo; then be,l; copy -- or bv,n for a tail call.
  if (isFarCallRelative(MI))
    return Tail ? 16 : 20;
  // addil; ldw; ldw; bb; depi; ldw; ldw; then be,l; copy -- or bv,n.
  return Tail ? 32 : 36;
}

bool PARISC::getZdepiField(uint64_t C, unsigned Bits, int &Im, unsigned &Pos,
                           unsigned &Len) {
  if (C == 0)
    return false;
  unsigned S = llvm::countr_zero(C);
  uint64_t V = C >> S;
  unsigned W = llvm::bit_width(V);
  if (V < 16)
    Im = V;
  else if ((V >> 4) == maskTrailingOnes<uint64_t>(W - 4))
    Im = int(V & 15) - 16;
  else
    return false;
  Pos = Bits - 1 - S;
  Len = W;
  return true;
}

bool PARISC::isAddImmBranch(unsigned Opc) {
  switch (Opc) {
  case PARISC::ADDIB_EQ:
  case PARISC::ADDIB_NE:
  case PARISC::ADDIB_LT:
  case PARISC::ADDIB_LE:
  case PARISC::ADDIB_GT:
  case PARISC::ADDIB_GE:
  case PARISC::ADDIB_D_EQ:
  case PARISC::ADDIB_D_NE:
  case PARISC::ADDIB_D_LT:
  case PARISC::ADDIB_D_LE:
  case PARISC::ADDIB_D_GT:
  case PARISC::ADDIB_D_GE:
    return true;
  default:
    return false;
  }
}

bool PARISC::isCompareImmBranch(unsigned Opc) {
  switch (Opc) {
  case PARISC::BBC_LT:
  case PARISC::BBC_GE:
  case PARISC::BBC_W_LT:
  case PARISC::BBC_W_GE:
  case PARISC::BBC_D_LT:
  case PARISC::BBC_D_GE:
  case PARISC::CMPIB_EQ:
  case PARISC::CMPIB_NE:
  case PARISC::CMPIB_LT:
  case PARISC::CMPIB_LE:
  case PARISC::CMPIB_ULT:
  case PARISC::CMPIB_ULE:
  case PARISC::CMPIB_GE:
  case PARISC::CMPIB_GT:
  case PARISC::CMPIB_UGE:
  case PARISC::CMPIB_UGT:
  case PARISC::CMPIB_D_EQ:
  case PARISC::CMPIB_D_NE:
  case PARISC::CMPIB_D_LT:
  case PARISC::CMPIB_D_LE:
  case PARISC::CMPIB_D_ULT:
  case PARISC::CMPIB_D_GE:
  case PARISC::CMPIB_D_GT:
  case PARISC::CMPIB_D_UGE:
    return true;
  default:
    return false;
  }
}

unsigned PARISC::getSwappedCompareBranch(unsigned Opc) {
  switch (Opc) {
  case PARISC::COMB_LT:
    return PARISC::COMB_GT;
  case PARISC::COMB_LE:
    return PARISC::COMB_GE;
  case PARISC::COMB_GT:
    return PARISC::COMB_LT;
  case PARISC::COMB_GE:
    return PARISC::COMB_LE;
  case PARISC::COMB_ULT:
    return PARISC::COMB_UGT;
  case PARISC::COMB_ULE:
    return PARISC::COMB_UGE;
  case PARISC::COMB_UGT:
    return PARISC::COMB_ULT;
  case PARISC::COMB_UGE:
    return PARISC::COMB_ULE;
  case PARISC::CMPB_D_LT:
    return PARISC::CMPB_D_GT;
  case PARISC::CMPB_D_LE:
    return PARISC::CMPB_D_GE;
  case PARISC::CMPB_D_GT:
    return PARISC::CMPB_D_LT;
  case PARISC::CMPB_D_GE:
    return PARISC::CMPB_D_LE;
  case PARISC::CMPB_D_ULT:
    return PARISC::CMPB_D_UGT;
  case PARISC::CMPB_D_ULE:
    return PARISC::CMPB_D_UGE;
  case PARISC::CMPB_D_UGT:
    return PARISC::CMPB_D_ULT;
  case PARISC::CMPB_D_UGE:
    return PARISC::CMPB_D_ULE;
  default:
    // = and <> are symmetric.
    return Opc;
  }
}

unsigned PARISC::getCompareImmBranch(unsigned Opc, int64_t &Imm) {
  assert(Imm != 0 && Imm >= -17 && Imm <= 16 && "not a cmpib immediate");
  // One past the five bits, a strict and a non-strict comparison trade the
  // constant for its neighbour, as gcc does: 16 <= x is 15 < x, and -17 < x is
  // -16 <= x.
  if (!isInt<5>(Imm)) {
    bool Up = Imm < 0;
    Imm += Up ? 1 : -1;
    switch (Opc) {
    case PARISC::COMB_LT:
      return Up ? getCompareImmBranch(PARISC::COMB_LE, Imm) : 0;
    case PARISC::COMB_LE:
      return Up ? 0 : getCompareImmBranch(PARISC::COMB_LT, Imm);
    case PARISC::COMB_GT:
      return Up ? 0 : getCompareImmBranch(PARISC::COMB_GE, Imm);
    case PARISC::COMB_GE:
      return Up ? getCompareImmBranch(PARISC::COMB_GT, Imm) : 0;
    case PARISC::COMB_ULT:
      return Up ? getCompareImmBranch(PARISC::COMB_ULE, Imm) : 0;
    case PARISC::COMB_ULE:
      return Up ? 0 : getCompareImmBranch(PARISC::COMB_ULT, Imm);
    case PARISC::COMB_UGT:
      return Up ? 0 : getCompareImmBranch(PARISC::COMB_UGE, Imm);
    case PARISC::COMB_UGE:
      return Up ? getCompareImmBranch(PARISC::COMB_UGT, Imm) : 0;
    case PARISC::CMPB_D_LT:
      return Up ? getCompareImmBranch(PARISC::CMPB_D_LE, Imm) : 0;
    case PARISC::CMPB_D_LE:
      return Up ? 0 : getCompareImmBranch(PARISC::CMPB_D_LT, Imm);
    case PARISC::CMPB_D_GT:
      return Up ? 0 : getCompareImmBranch(PARISC::CMPB_D_GE, Imm);
    case PARISC::CMPB_D_GE:
      return Up ? getCompareImmBranch(PARISC::CMPB_D_GT, Imm) : 0;
    // cmpib,* has <<, and >>= only, so -17 is out of reach for these.
    case PARISC::CMPB_D_ULE:
      return Up ? 0 : getCompareImmBranch(PARISC::CMPB_D_ULT, Imm);
    case PARISC::CMPB_D_UGT:
      return Up ? 0 : getCompareImmBranch(PARISC::CMPB_D_UGE, Imm);
    default:
      return 0;
    }
  }
  switch (Opc) {
  case PARISC::COMB_EQ:
    return PARISC::CMPIB_EQ;
  case PARISC::COMB_NE:
    return PARISC::CMPIB_NE;
  case PARISC::COMB_LT:
    return PARISC::CMPIB_LT;
  case PARISC::COMB_LE:
    return PARISC::CMPIB_LE;
  case PARISC::COMB_GT:
    return PARISC::CMPIB_GT;
  case PARISC::COMB_GE:
    return PARISC::CMPIB_GE;
  case PARISC::COMB_ULT:
    return PARISC::CMPIB_ULT;
  case PARISC::COMB_ULE:
    return PARISC::CMPIB_ULE;
  case PARISC::COMB_UGT:
    return PARISC::CMPIB_UGT;
  case PARISC::COMB_UGE:
    return PARISC::CMPIB_UGE;
  case PARISC::CMPB_D_EQ:
    return PARISC::CMPIB_D_EQ;
  case PARISC::CMPB_D_NE:
    return PARISC::CMPIB_D_NE;
  case PARISC::CMPB_D_LT:
    return PARISC::CMPIB_D_LT;
  case PARISC::CMPB_D_LE:
    return PARISC::CMPIB_D_LE;
  case PARISC::CMPB_D_GT:
    return PARISC::CMPIB_D_GT;
  case PARISC::CMPB_D_GE:
    return PARISC::CMPIB_D_GE;
  case PARISC::CMPB_D_ULT:
    return PARISC::CMPIB_D_ULT;
  case PARISC::CMPB_D_UGE:
    return PARISC::CMPIB_D_UGE;
  // Neither wraps: Imm is not zero, and Imm - 1 still fits.
  case PARISC::CMPB_D_ULE:
    if (Imm == -16)
      return 0;
    --Imm;
    return PARISC::CMPIB_D_ULT;
  case PARISC::CMPB_D_UGT:
    if (Imm == -16)
      return 0;
    --Imm;
    return PARISC::CMPIB_D_UGE;
  default:
    return 0;
  }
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
  // An FP compare and branch: its fourth operand, the compare, is condition too.
  case PARISC::FCMPBR32:
  case PARISC::FCMPBR64:
    return true;
  default:
    // Same leading operands, with the first an immediate.
    return PARISC::isCompareImmBranch(Opc);
  }
}

static bool isFCmpBr(unsigned Opc) {
  return Opc == PARISC::FCMPBR32 || Opc == PARISC::FCMPBR64;
}

// The compare true exactly when \p Opc is not, with NaNs.
static unsigned getInverseFCmp(unsigned Opc) {
  static const std::pair<unsigned, unsigned> Pairs[] = {
      {PARISC::FCMP_EQ_SGL, PARISC::FCMP_UNE_SGL},
      {PARISC::FCMP_EQ_DBL, PARISC::FCMP_UNE_DBL},
      {PARISC::FCMP_NE_SGL, PARISC::FCMP_UEQ_SGL},
      {PARISC::FCMP_NE_DBL, PARISC::FCMP_UEQ_DBL},
      {PARISC::FCMP_LT_SGL, PARISC::FCMP_NOT_LT_SGL},
      {PARISC::FCMP_LT_DBL, PARISC::FCMP_NOT_LT_DBL},
      {PARISC::FCMP_LE_SGL, PARISC::FCMP_NOT_LE_SGL},
      {PARISC::FCMP_LE_DBL, PARISC::FCMP_NOT_LE_DBL},
      {PARISC::FCMP_GT_SGL, PARISC::FCMP_NOT_GT_SGL},
      {PARISC::FCMP_GT_DBL, PARISC::FCMP_NOT_GT_DBL},
      {PARISC::FCMP_GE_SGL, PARISC::FCMP_NOT_GE_SGL},
      {PARISC::FCMP_GE_DBL, PARISC::FCMP_NOT_GE_DBL},
      {PARISC::FCMP_ORD_SGL, PARISC::FCMP_UNO_SGL},
      {PARISC::FCMP_ORD_DBL, PARISC::FCMP_UNO_DBL},
  };
  for (auto [A, B] : Pairs) {
    if (Opc == A)
      return B;
    if (Opc == B)
      return A;
  }
  llvm_unreachable("FP compare without an inverse");
}

bool PARISCInstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                    MachineBasicBlock *&TBB,
                                    MachineBasicBlock *&FBB,
                                    SmallVectorImpl<MachineOperand> &Cond,
                                    bool AllowModify) const {
  MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
  if (I == MBB.end())
    return false;
  // A block that ends in anything but a terminator falls through.
  if (!isUnpredicatedTerminator(*I))
    return false;

  unsigned LastOpc = I->getOpcode();

  // Conditional branch only: COMB r1, r2, target
  if (isCOMB(LastOpc)) {
    TBB = I->getOperand(2).getMBB();
    Cond.push_back(MachineOperand::CreateImm(LastOpc));
    Cond.push_back(I->getOperand(0));
    Cond.push_back(I->getOperand(1));
    if (isFCmpBr(LastOpc))
      Cond.push_back(I->getOperand(3));
    return false;
  }

  if (LastOpc != PARISC::BRANCH)
    return true; // cannot analyze

  // Unconditional branch; look for a preceding conditional branch.
  TBB = I->getOperand(0).getMBB();

  // A branch to the layout successor is a fall-through. Callers that may
  // modify the block expect it gone: BranchFolder, for one, treats such a
  // block as falling through and appends a branch to the next block when it
  // moves it, which would leave two unconditional branches behind.
  if (AllowModify && MBB.isLayoutSuccessor(TBB)) {
    I->eraseFromParent();
    TBB = nullptr;
    return analyzeBranch(MBB, TBB, FBB, Cond, AllowModify);
  }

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
  if (isFCmpBr(PrevOpc))
    Cond.push_back(I->getOperand(3));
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
  MachineInstrBuilder CondMI =
      BuildMI(&MBB, DL, get(Opc)).add(Cond[1]).add(Cond[2]).addMBB(TBB);
  if (PARISC::isCompareImmBranch(Opc))
    CondMI.addImm(0); // not nullified
  else if (isFCmpBr(Opc))
    CondMI.add(Cond[3]);
  if (BytesAdded)
    *BytesAdded += getInstSizeInBytes(*CondMI);
  if (!FBB)
    return 1;
  MachineInstr &MI = *BuildMI(&MBB, DL, get(PARISC::BRANCH)).addMBB(FBB);
  if (BytesAdded)
    *BytesAdded += getInstSizeInBytes(MI);
  return 2;
}

bool PARISCInstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  unsigned Opc = Cond[0].getImm();
  if (isFCmpBr(Opc)) {
    assert(Cond.size() == 4 && "Invalid PA-RISC FP branch condition!");
    Cond[3].setImm(getInverseFCmp(Cond[3].getImm()));
    return false;
  }
  assert(Cond.size() == 3 && "Invalid PA-RISC branch condition!");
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
  case PARISC::CMPIB_EQ:
    Rev = PARISC::CMPIB_NE;
    break;
  case PARISC::CMPIB_NE:
    Rev = PARISC::CMPIB_EQ;
    break;
  case PARISC::CMPIB_LT:
    Rev = PARISC::CMPIB_GE;
    break;
  case PARISC::CMPIB_GE:
    Rev = PARISC::CMPIB_LT;
    break;
  case PARISC::CMPIB_LE:
    Rev = PARISC::CMPIB_GT;
    break;
  case PARISC::CMPIB_GT:
    Rev = PARISC::CMPIB_LE;
    break;
  case PARISC::CMPIB_ULT:
    Rev = PARISC::CMPIB_UGE;
    break;
  case PARISC::CMPIB_UGE:
    Rev = PARISC::CMPIB_ULT;
    break;
  case PARISC::CMPIB_ULE:
    Rev = PARISC::CMPIB_UGT;
    break;
  case PARISC::CMPIB_UGT:
    Rev = PARISC::CMPIB_ULE;
    break;
  case PARISC::BBC_LT:
    Rev = PARISC::BBC_GE;
    break;
  case PARISC::BBC_GE:
    Rev = PARISC::BBC_LT;
    break;
  case PARISC::BBC_W_LT:
    Rev = PARISC::BBC_W_GE;
    break;
  case PARISC::BBC_W_GE:
    Rev = PARISC::BBC_W_LT;
    break;
  case PARISC::BBC_D_LT:
    Rev = PARISC::BBC_D_GE;
    break;
  case PARISC::BBC_D_GE:
    Rev = PARISC::BBC_D_LT;
    break;
  case PARISC::CMPIB_D_EQ:
    Rev = PARISC::CMPIB_D_NE;
    break;
  case PARISC::CMPIB_D_NE:
    Rev = PARISC::CMPIB_D_EQ;
    break;
  case PARISC::CMPIB_D_LT:
    Rev = PARISC::CMPIB_D_GE;
    break;
  case PARISC::CMPIB_D_GE:
    Rev = PARISC::CMPIB_D_LT;
    break;
  case PARISC::CMPIB_D_LE:
    Rev = PARISC::CMPIB_D_GT;
    break;
  case PARISC::CMPIB_D_GT:
    Rev = PARISC::CMPIB_D_LE;
    break;
  case PARISC::CMPIB_D_ULT:
    Rev = PARISC::CMPIB_D_UGE;
    break;
  case PARISC::CMPIB_D_UGE:
    Rev = PARISC::CMPIB_D_ULT;
    break;
  default:
    return true;
  }
  Cond[0].setImm(Rev);
  return false;
}

MCInst PARISCInstrInfo::getNop() const { return MCInstBuilder(PARISC::NOP); }

// A computed-goto interpreter gives each handler its own dispatch, an
// indirect branch the PA-8900 predicts by its address.  Every dispatch block
// ends in the same few instructions and precedes every handler, so tail
// merging folds them back into a few shared branches, each of which then
// mispredicts whenever its handlers' successors differ.
unsigned PARISCInstrInfo::getTailMergeSize(const MachineFunction &MF) const {
  if (any_of(MF, [](const MachineBasicBlock &MBB) {
        return MBB.isIRBlockAddressTaken();
      }))
    return std::numeric_limits<unsigned>::max();
  return TargetInstrInfo::getTailMergeSize(MF);
}

unsigned PARISCInstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  // A branch bundled with the instruction that fills its delay slot: each
  // instruction's own size, without the NOP the branch would otherwise carry.
  if (MI.isBundle()) {
    unsigned Size = 0;
    for (auto I = std::next(MI.getIterator());
         I != MI.getParent()->instr_end() && I->isInsideBundle(); ++I)
      Size += getInstSizeInBytes(*I) - (PARISC::hasDelaySlot(*I) ? 4 : 0);
    return Size;
  }
  switch (MI.getOpcode()) {
  // Pseudos expanded to multiple machine instructions in the AsmPrinter.
  case PARISC::PARISC_FSETCC32:
  case PARISC::PARISC_FSETCC64:
    return 16; // ldo; fcmp; ftest; ldo
  case PARISC::FCMPBR32:
  case PARISC::FCMPBR64:
    return 16; // fcmp; ftest; b; nop
  case PARISC::FTESTBR:
    return 12; // ftest; b; nop
  case PARISC::BRANCH:
    return MI.isInsideBundle() ? 4 : 8; // b; nop, or b,n in the slot of a comb,n
  case PARISC::PARISC_CLR_SETI:
  case PARISC::PARISC_ICLR_SETI:
  case PARISC::PARISC_CLR_ALU:
  case PARISC::PARISC_ICLR_ALU:
  case PARISC::PARISC_CLR_LDO:
  case PARISC::PARISC_ICLR_LDO:
  case PARISC::PARISC_CLR_SETI_D:
  case PARISC::PARISC_ICLR_SETI_D:
  case PARISC::PARISC_CLR_ALU_D:
  case PARISC::PARISC_ICLR_ALU_D:
  case PARISC::PARISC_CLR_LDO_D:
  case PARISC::PARISC_ICLR_LDO_D:
  case PARISC::PARISC_CLR_MOV:
  case PARISC::PARISC_ICLR_MOV:
  case PARISC::PARISC_CLR_LDI:
  case PARISC::PARISC_ICLR_LDI:
  case PARISC::PARISC_CLR_MOV_D:
  case PARISC::PARISC_ICLR_MOV_D:
  case PARISC::PARISC_CLR_LDI_D:
  case PARISC::PARISC_ICLR_LDI_D:
    return 8; // cmpclr/cmpiclr; ldi/op/ldo
  case PARISC::LOAD_FUNC_PLABEL:
  case PARISC::LOAD_FUNC_PLABEL64:
    return 12; // addil; ldw/ldd; ldw/ldd
  case PARISC::PARISC_FENCE:
    return 12; // ldo; dep/depd; ldcw/ldcw,co
  case PARISC::PARISC_STORE_UNALIGNED:
    return 24; // depw,z; mtsar; shrpw; stby,b; extrw,u,=; stby,e
  case TargetOpcode::PATCHABLE_FUNCTION_ENTER:
    return 4 * MI.getMF()->getFunction().getFnAttributeAsParsedInteger(
                   "patchable-function-entry");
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
  case PARISC::FAR_CALL:
  case PARISC::FAR_TAIL_CALL:
    return PARISC::getFarCallSize(MI);
  case PARISC::FAR_DYNCALL:
    return 24; // bb; depi; ldw; ldw; be,l; copy
  case PARISC::TAIL_CALL_INDIRECT:
    return 20; // bb; depi; ldw; ldw; bv,n
  case PARISC::TAIL_CALL_INDIRECT_CODE:
    return 4; // bv,n
  case PARISC::FAR_MILLICALL:
  case PARISC::FAR_MILLI_DIV:
    return 20; // bl; addil; ldo; be,l; nop
  case PARISC::CALLR_LONG:
    return 12; // ldd; bve,l; nop
  case PARISC::MILLICALL_LONG:
  case PARISC::BL_MILLI_DIV_LONG:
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
  if (PARISC::hasDelaySlot(MI))
    return 8;
  if (MI.isPseudo())
    return 0;
  return 4;
}

bool PARISCInstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                            int64_t BrOffset) const {
  switch (BranchOpc) {
  case PARISC::BRANCH:
    // b has a 17-bit word displacement (+/-256 KiB).  Keep a small margin.
    return BrOffset >= -(1 << 18) + 8 && BrOffset <= (1 << 18) - 8;
  case PARISC::FTESTBR:
  case PARISC::FCMPBR32:
  case PARISC::FCMPBR64:
    // The b is at most two instructions into the pseudo.
    return BrOffset >= -(1 << 18) + 16 && BrOffset <= (1 << 18) - 16;
  default:
    // comb has a 12-bit word displacement (+/-8 KiB).  Keep a small margin.
    return BrOffset >= -(1 << 13) + 8 && BrOffset <= (1 << 13) - 8;
  }
}

MachineBasicBlock *
PARISCInstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  // For comb and cmpib the target is operand 2 (cmpib's nullify flag follows
  // it); for an unconditional branch, operand 0.
  for (const MachineOperand &MO : MI.explicit_operands())
    if (MO.isMBB())
      return MO.getMBB();
  llvm_unreachable("branch without a destination block");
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
  MachineMemOperand *MMO =
      getStackSlotMMO(MBB, FrameIndex, MachineMemOperand::MOLoad);
  if (PARISC::GR64RegClass.hasSubClassEq(RC)) {
    BuildMI(MBB, MBBI, DL, get(PARISC::LDW_PAIR), DestReg)
        .addFrameIndex(FrameIndex)
        .addImm(0)
        .addMemOperand(MMO)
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
      .addMemOperand(MMO)
      .setMIFlags(Flags);
}

// ldil's value, for the peephole optimizer to offer foldImmediate its uses.
bool PARISCInstrInfo::getConstValDefinedInReg(const MachineInstr &MI,
                                              const Register Reg,
                                              int64_t &ImmVal) const {
  if ((MI.getOpcode() != PARISC::LDIL && MI.getOpcode() != PARISC::LDIL64) ||
      !MI.getOperand(1).isImm() || MI.getOperand(0).getReg() != Reg)
    return false;
  ImmVal = int32_t(uint32_t(MI.getOperand(1).getImm()) << 11);
  return true;
}

// The moves a call-site value can be traced through: copy, which is or with
// %r0, and fcpy.
std::optional<DestSourcePair>
PARISCInstrInfo::isCopyInstrImpl(const MachineInstr &MI) const {
  switch (MI.getOpcode()) {
  case PARISC::COPY_I32:
  case PARISC::FCPY_SGL:
  case PARISC::FCPY_DBL:
    return DestSourcePair{MI.getOperand(0), MI.getOperand(1)};
  default:
    return std::nullopt;
  }
}

// ldo adds its displacement to a register, or makes a constant of it from %r0.
std::optional<RegImmPair>
PARISCInstrInfo::isAddImmediate(const MachineInstr &MI, Register Reg) const {
  unsigned Opc = MI.getOpcode();
  if ((Opc != PARISC::LDO && Opc != PARISC::LDO64) ||
      MI.getOperand(0).getReg() != Reg || !MI.getOperand(1).isReg() ||
      !MI.getOperand(2).isImm())
    return std::nullopt;
  return RegImmPair{MI.getOperand(1).getReg(), MI.getOperand(2).getImm()};
}

// A value built from %r0 is described as the constant it is: a debugger reads
// DWARF register 0 as the processor status word, not as the zero register.
// ldil is a constant too, which lets ldil and ldo describe a word.
std::optional<ParamLoadedValue>
PARISCInstrInfo::describeLoadedValue(const MachineInstr &MI,
                                     Register Reg) const {
  DIExpression *Expr =
      DIExpression::get(MI.getMF()->getFunction().getContext(), {});
  int64_t Imm;
  if (getConstValDefinedInReg(MI, Reg, Imm))
    return ParamLoadedValue(MachineOperand::CreateImm(Imm), Expr);
  if (auto RegImm = isAddImmediate(MI, Reg))
    if (RegImm->Reg == PARISC::R0)
      return ParamLoadedValue(MachineOperand::CreateImm(RegImm->Imm), Expr);
  if (auto DestSrc = isCopyInstr(MI))
    if (DestSrc->Destination->getReg() == Reg &&
        DestSrc->Source->getReg() == PARISC::R0)
      return ParamLoadedValue(MachineOperand::CreateImm(0), Expr);
  // extrd rN,63,32 widens a word to pass it in a doubleword register.
  unsigned Opc = MI.getOpcode();
  if ((Opc == PARISC::SEXTD32 || Opc == PARISC::ZEXTD32) &&
      MI.getOperand(0).getReg() == Reg && MI.getOperand(1).isReg()) {
    unsigned Enc =
        Opc == PARISC::SEXTD32 ? dwarf::DW_ATE_signed : dwarf::DW_ATE_unsigned;
    Expr = DIExpression::get(Expr->getContext(),
                             {dwarf::DW_OP_LLVM_convert, 32, Enc,
                              dwarf::DW_OP_LLVM_convert, 64, Enc});
    return ParamLoadedValue(MI.getOperand(1), Expr);
  }
  return TargetInstrInfo::describeLoadedValue(MI, Reg);
}

// A constant built by ldil and ldo is one zdepi (depdi,z for a doubleword, of
// the value ldil sign-extends), as gcc, when it is a shifted run or small
// value.  This waits until after MachineCSE and MachineLICM so
// an ldil shared by several constants, each then one ldo, is left alone: a
// zdepi there saves nothing, and taking a use from the shared register has
// cost inflate a quarter of a percent in spills.
bool PARISCInstrInfo::foldImmediate(MachineInstr &UseMI, MachineInstr &DefMI,
                                    Register Reg,
                                    MachineRegisterInfo *MRI) const {
  int64_t Hi;
  bool D = DefMI.getOpcode() == PARISC::LDIL64;
  if (!getConstValDefinedInReg(DefMI, Reg, Hi) ||
      UseMI.getOpcode() != (D ? PARISC::LDO64 : PARISC::LDO) ||
      UseMI.getOperand(1).getReg() != Reg || !UseMI.getOperand(2).isImm() ||
      !MRI->hasOneNonDBGUse(Reg))
    return false;
  uint64_t V = Hi + UseMI.getOperand(2).getImm();
  int Im;
  unsigned Pos, Len;
  if (!PARISC::getZdepiField(D ? V : uint32_t(V), D ? 64 : 32, Im, Pos, Len))
    return false;
  UseMI.setDesc(get(D ? PARISC::DEPDIZ64 : PARISC::ZDEPI));
  UseMI.removeOperand(2);
  UseMI.removeOperand(1);
  MachineInstrBuilder(*UseMI.getMF(), UseMI).addImm(Im).addImm(Pos).addImm(Len);
  DefMI.eraseFromParent();
  return true;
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

// A constant hoisted out of a loop with a call lives across the call in a
// callee-saved register, saved at every entry to the function whether or not
// the loop runs.  An ldi or ldil costs less where it is used.
bool PARISCInstrInfo::shouldHoist(const MachineInstr &MI,
                                  const MachineLoop *FromLoop) const {
  unsigned Opc = MI.getOpcode();
  bool IsConstant = Opc == PARISC::LDIL || Opc == PARISC::LDIL64;
  if (Opc == PARISC::LDO || Opc == PARISC::LDO64)
    IsConstant = MI.getOperand(1).isReg() &&
                 MI.getOperand(1).getReg() == PARISC::R0;
  if (!IsConstant)
    return true;
  for (const MachineBasicBlock *MBB : FromLoop->blocks())
    for (const MachineInstr &I : *MBB)
      if (I.isCall())
        return false;
  return true;
}
