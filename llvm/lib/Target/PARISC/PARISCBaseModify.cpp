//===-- PARISCBaseModify.cpp - Fold ldo into a load or store --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A load or store can step its base register, after the access with ,ma and
// before it with ,mb, so
//
//   fldd 0(%r4), %fr4
//   ldo 8(%r4), %r4
//
// is one instruction, fldd,ma 8(%r4), %fr4.  On the PA-8000 family the two
// shapes run at the same rate on one base, and a read of the base straight
// after is free, so this saves a slot in the fetch and retire groups and costs
// nothing.
//
// Selection could form these, but the step of a pointer and its accesses are
// often in the wrong order or apart, with other accesses through the same
// pointer between them; here all that is settled.  The step moves to an access
// that reads the address it steps from or to, in the block, past anything that
// only reads the pointer as the base of a displacement, whose displacement is
// then corrected.
//
// A step too long for the five bits of the short forms takes the long forms,
// which make it two steps of eight in a loop unrolled twice one instruction, and
// which for FP are PA 2.0's, and for ldw and stw are ,ma forward and ,mb back.
//
// This is for a pointer register in narrow mode, not the stack pointer, whose
// steps the unwind information describes.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/InitializePasses.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-base-modify"

STATISTIC(NumFolded, "Number of ldo folded into a load or store");

namespace {
class PARISCBaseModify : public MachineFunctionPass {
public:
  static char ID;
  PARISCBaseModify() : MachineFunctionPass(ID) {}
  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override {
    return "PA-RISC base modify formation";
  }
  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setNoVRegs();
  }

private:
  bool foldStep(MachineInstr &Ldo);
  const PARISCSubtarget *ST = nullptr;
  const TargetInstrInfo *TII = nullptr;
  const TargetRegisterInfo *TRI = nullptr;
};

// An access with a displacement, and how far it can move.
struct Form {
  unsigned Opc, Post, Pre;
  bool Store;
  int DispBits;
  int Align;
  // The forms for a long step, or 0, and the multiple of which it must be.
  unsigned LongPost = 0, LongPre = 0;
  int LongAlign = 1;
  bool PA20 = false;
};
} // end anonymous namespace

char PARISCBaseModify::ID = 0;
INITIALIZE_PASS(PARISCBaseModify, DEBUG_TYPE, "PA-RISC base modify formation",
                false, false)

FunctionPass *llvm::createPARISCBaseModifyPass() {
  return new PARISCBaseModify();
}

static const Form Forms[] = {
    {PARISC::LDB, PARISC::LDB_MA_WB, PARISC::LDB_MB_WB, false, 14, 1},
    {PARISC::LDH, PARISC::LDH_MA_WB, PARISC::LDH_MB_WB, false, 14, 1},
    {PARISC::LDW, PARISC::LDW_MA_WB, PARISC::LDW_MB_WB, false, 14, 1,
     PARISC::LDWM_WB, PARISC::LDWM_WB},
    {PARISC::STB, PARISC::STB_MA_WB, PARISC::STB_MB_WB, true, 14, 1},
    {PARISC::STH, PARISC::STH_MA_WB, PARISC::STH_MB_WB, true, 14, 1},
    {PARISC::STW, PARISC::STW_MA_WB, PARISC::STW_MB_WB, true, 14, 1,
     PARISC::STWM_WB, PARISC::STWM_WB},
    {PARISC::FLDWS, PARISC::FLDW_MA_WB, PARISC::FLDW_MB_WB, false, 5, 1,
     PARISC::FLDWL_MA_WB, PARISC::FLDWL_MB_WB, 4, true},
    {PARISC::FLDDS, PARISC::FLDD_MA_WB, PARISC::FLDD_MB_WB, false, 5, 1,
     PARISC::FLDDL_MA_WB, PARISC::FLDDL_MB_WB, 8, true},
    {PARISC::FSTWS, PARISC::FSTW_MA_WB, PARISC::FSTW_MB_WB, true, 5, 1,
     PARISC::FSTWL_MA_WB, PARISC::FSTWL_MB_WB, 4, true},
    {PARISC::FSTDS, PARISC::FSTD_MA_WB, PARISC::FSTD_MB_WB, true, 5, 1,
     PARISC::FSTDL_MA_WB, PARISC::FSTDL_MB_WB, 8, true},
    {PARISC::FLDW, PARISC::FLDW_MA_WB, PARISC::FLDW_MB_WB, false, 14, 4,
     PARISC::FLDWL_MA_WB, PARISC::FLDWL_MB_WB, 4, true},
    {PARISC::FLDD, PARISC::FLDD_MA_WB, PARISC::FLDD_MB_WB, false, 14, 8,
     PARISC::FLDDL_MA_WB, PARISC::FLDDL_MB_WB, 8, true},
    {PARISC::FSTW, PARISC::FSTW_MA_WB, PARISC::FSTW_MB_WB, true, 14, 4,
     PARISC::FSTWL_MA_WB, PARISC::FSTWL_MB_WB, 4, true},
    {PARISC::FSTD, PARISC::FSTD_MA_WB, PARISC::FSTD_MB_WB, true, 14, 8,
     PARISC::FSTDL_MA_WB, PARISC::FSTDL_MB_WB, 8, true},
};

static const Form *getForm(const MachineInstr &MI) {
  for (const Form &F : Forms)
    if (F.Opc == MI.getOpcode())
      return &F;
  return nullptr;
}

// The operand indices of an access: a load is (value, base, disp) with the
// value a def, a store the same with the value a use.
static constexpr unsigned ValueIdx = 0, BaseIdx = 1, DispIdx = 2;

// R is this access's base and nothing else.  ,ma and ,mb leave the value of a
// load or store of the base itself undefined.
static bool usesBaseOnly(const MachineInstr &MI, Register R) {
  return MI.getOperand(BaseIdx).getReg() == R &&
         MI.getOperand(DispIdx).isImm() && MI.getOperand(ValueIdx).getReg() != R;
}

static bool dispFits(const Form &F, int64_t D) {
  return isIntN(F.DispBits, D) && D % F.Align == 0;
}

// The form of access F that makes step K, reading the address where the step
// starts or where it ends, or 0.
static unsigned stepForm(const Form &F, int64_t K, bool Pre,
                         const PARISCSubtarget &ST) {
  if (isInt<5>(K))
    return Pre ? F.Pre : F.Post;
  if (!F.LongPost || !isInt<14>(K) || K % F.LongAlign != 0 ||
      (F.PA20 && !ST.hasPA20Insns()))
    return 0;
  // ldw and stw have the two long forms only by the sign of the step.
  if (F.LongPost == F.LongPre && Pre != (K < 0))
    return 0;
  return Pre ? F.LongPre : F.LongPost;
}

bool PARISCBaseModify::foldStep(MachineInstr &Ldo) {
  MachineBasicBlock &MBB = *Ldo.getParent();
  Register R = Ldo.getOperand(0).getReg();
  if (R != Ldo.getOperand(1).getReg() || !Ldo.getOperand(2).isImm() ||
      R == PARISC::R30 || R == PARISC::R0 ||
      Ldo.getFlag(MachineInstr::FrameSetup) ||
      Ldo.getFlag(MachineInstr::FrameDestroy))
    return false;
  int64_t K = Ldo.getOperand(2).getImm();
  if (K == 0 || !isInt<14>(K))
    return false;

  // Walk away from the step in one direction for the access to fold it into.
  // Back, the accesses passed will see the base stepped already, and read
  // K less from it; forward, they will see it not yet stepped, and read K more.
  auto Search = [&](bool Back) {
    // The base as the access reads it, relative to the value before the step.
    int64_t Stepped = Back ? 0 : K;
    SmallVector<MachineInstr *, 8> Passed, Debug;
    MachineBasicBlock::iterator I = Ldo.getIterator();
    const int64_t Fix = Back ? -K : K;
    for (unsigned Steps = 0; Steps < 32; ++Steps) {
      if (Back) {
        if (I == MBB.begin())
          return false;
        --I;
      } else if (++I == MBB.end()) {
        return false;
      }
      MachineInstr &MI = *I;
      if (MI.isDebugInstr()) {
        if (MI.isDebugValue() && MI.hasDebugOperandForReg(R))
          Debug.push_back(&MI);
        continue;
      }
      const Form *F = getForm(MI);
      if (!F || !usesBaseOnly(MI, R)) {
        if (MI.isCall() || MI.isTerminator() || MI.isInlineAsm() ||
            MI.readsRegister(R, TRI) || MI.modifiesRegister(R, TRI))
          return false;
        continue;
      }
      // Is the address read here where the step starts or where it ends?
      int64_t Addr = MI.getOperand(DispIdx).getImm() + Stepped;
      unsigned Opc = Addr == 0   ? stepForm(*F, K, /*Pre=*/false, *ST)
                     : Addr == K ? stepForm(*F, K, /*Pre=*/true, *ST)
                                 : 0;
      if (!Opc) {
        if (!dispFits(*F, MI.getOperand(DispIdx).getImm() + Fix))
          return false;
        Passed.push_back(&MI);
        continue;
      }

      MachineOperand &Value = MI.getOperand(ValueIdx);
      bool Dead = Back ? Passed.empty() && Ldo.getOperand(0).isDead()
                       : MI.getOperand(BaseIdx).isKill();
      auto B = BuildMI(MBB, MI, MI.getDebugLoc(), TII->get(Opc));
      B.addReg(R, RegState::Define | getDeadRegState(Dead));
      if (F->Store)
        B.addReg(Value.getReg(), getKillRegState(Value.isKill()));
      else
        B.addReg(Value.getReg(), RegState::Define |
                                     getDeadRegState(Value.isDead()));
      B.addReg(R).addImm(K);
      B.cloneMemRefs(MI);
      B->setFlags(MI.getFlags());
      for (MachineInstr *P : Passed) {
        MachineOperand &D = P->getOperand(DispIdx);
        D.setImm(D.getImm() + Fix);
      }
      // The moved step leaves a location between the two wrong by K.
      for (MachineInstr *D : Debug)
        D->setDebugValueUndef();
      MI.eraseFromParent();
      Ldo.eraseFromParent();
      return true;
    }
    return false;
  };
  return Search(/*Back=*/true) || Search(/*Back=*/false);
}

bool PARISCBaseModify::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()) ||
      MF.getSubtarget<PARISCSubtarget>().isWide())
    return false;
  ST = &MF.getSubtarget<PARISCSubtarget>();
  TII = MF.getSubtarget().getInstrInfo();
  TRI = MF.getSubtarget().getRegisterInfo();

  // A fold erases an access as well as the step, so find the steps first.
  SmallVector<MachineInstr *, 32> Steps;
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : MBB)
      if (MI.getOpcode() == PARISC::LDO)
        Steps.push_back(&MI);

  bool Changed = false;
  for (MachineInstr *MI : Steps)
    if (foldStep(*MI)) {
      ++NumFolded;
      Changed = true;
    }
  return Changed;
}
