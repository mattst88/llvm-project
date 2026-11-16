//===-- AlphaZeroUndefFP.cpp - Give undefined FP registers a zero ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// LLVM treats floating-point arithmetic as free of side effects, so SimplifyCFG
// speculates an fadd into a select even when one of its operands is undef on
// the path that discards the sum.  An undefined register holds whatever was
// there before, often a pointer or an integer, and on Alpha the bits of either
// read as a denormal.  Outside -mieee an arithmetic instruction that meets a
// denormal operand traps, and the program dies of SIGFPE computing a value it
// was going to throw away.  Olden/power added a stack slot that only its
// recursive path stores to, and died depending on what an earlier call had
// left there.
//
// gcc never sees this, as -ftrapping-math keeps it from speculating the
// arithmetic.  This gives each undefined floating-point register a zero
// instead, which no instruction traps on.  The copy from $f31 coalesces away,
// and the instructions that read it read $f31.  It runs at -O0 too.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "AlphaInstrInfo.h"
#include "AlphaSubtarget.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"

using namespace llvm;

#define ALPHA_ZERO_UNDEF_FP_NAME "Alpha zero undefined FP registers"

namespace {
class AlphaZeroUndefFP : public MachineFunctionPass {
public:
  static char ID;
  AlphaZeroUndefFP() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
    MachineRegisterInfo &MRI = MF.getRegInfo();
    bool Changed = false;
    for (MachineBasicBlock &MBB : MF) {
      for (MachineInstr &MI : MBB) {
        if (!isUndefFP(MI, MRI))
          continue;
        while (MI.getNumOperands() > 1)
          MI.removeOperand(1);
        MI.setDesc(TII->get(TargetOpcode::COPY));
        MI.addOperand(MF, MachineOperand::CreateReg(Alpha::F31, false));
        Changed = true;
      }
    }
    return Changed;
  }

  // An undefined FP register, or one moved from an undefined integer
  // register, as GlobalISel moves an undefined s64 it has assigned to the
  // integer bank.
  static bool isUndefFP(const MachineInstr &MI,
                        const MachineRegisterInfo &MRI) {
    if (MI.getNumOperands() == 0 || !MI.getOperand(0).isReg())
      return false;
    Register Reg = MI.getOperand(0).getReg();
    if (!Reg.isVirtual() || MRI.use_nodbg_empty(Reg))
      return false;
    if (MI.getOpcode() == Alpha::ITOFT || MI.getOpcode() == Alpha::ITOFS) {
      Register Src = MI.getOperand(1).getReg();
      const MachineInstr *Def = Src.isVirtual() ? MRI.getVRegDef(Src) : nullptr;
      return Def && Def->isImplicitDef();
    }
    if (!MI.isImplicitDef())
      return false;
    const TargetRegisterClass *RC = MRI.getRegClassOrNull(Reg);
    return RC && RC->contains(Alpha::F31);
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

  StringRef getPassName() const override { return ALPHA_ZERO_UNDEF_FP_NAME; }
};
} // end anonymous namespace

char AlphaZeroUndefFP::ID = 0;

INITIALIZE_PASS(AlphaZeroUndefFP, "alpha-zero-undef-fp",
                ALPHA_ZERO_UNDEF_FP_NAME, false, false)

FunctionPass *llvm::createAlphaZeroUndefFP() { return new AlphaZeroUndefFP(); }
