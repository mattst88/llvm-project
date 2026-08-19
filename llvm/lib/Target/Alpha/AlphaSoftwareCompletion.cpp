//===-- AlphaSoftwareCompletion.cpp - Keep /s results off their inputs ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Under -mieee a floating-point instruction that underflows, or meets a
// denormal or a non-finite operand, traps to the operating system, which
// completes it in software: it decodes the trapping instruction, reads its
// input registers, computes the IEEE result and writes it to the destination.
// By then the hardware has already written its own result -- for an underflow,
// a zero -- to the destination, so if the destination is also an input the
// handler computes from that zero instead of the operand.  `mult/su $f1, $f10,
// $f1' whose product underflows ends up with 0 * $f10, a zero of the wrong
// sign; tramp3d's Adv5 momentum flux went NaN that way on a 21364.  qemu
// completes the instruction in one step and never shows it.
//
// The Architecture Handbook's trap shadow rules (4.7.7.3.1) forbid it, and gcc
// keeps to them by allowing only an earlyclobber destination for every
// trapping pattern once alpha_fptm >= ALPHA_FPTM_SU (alpha.md).  This marks the
// destination of each such instruction early-clobber before register
// allocation, which is the same thing for both instruction selectors.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "AlphaInstrInfo.h"
#include "AlphaSubtarget.h"
#include "llvm/CodeGen/MachineFunctionPass.h"

using namespace llvm;

#define ALPHA_SOFTWARE_COMPLETION_NAME                                         \
  "Alpha software-completion register constraints"

namespace {
class AlphaSoftwareCompletion : public MachineFunctionPass {
public:
  static char ID;
  AlphaSoftwareCompletion() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    const AlphaSubtarget &ST = MF.getSubtarget<AlphaSubtarget>();
    bool Changed = false;
    for (MachineBasicBlock &MBB : MF) {
      for (MachineInstr &MI : MBB) {
        if (!hasSoftwareCompletion(MI, ST))
          continue;
        for (MachineOperand &MO : MI.defs()) {
          if (MO.isReg() && MO.getReg().isVirtual() && !MO.isEarlyClobber()) {
            MO.setIsEarlyClobber();
            Changed = true;
          }
        }
      }
    }
    return Changed;
  }

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

  StringRef getPassName() const override {
    return ALPHA_SOFTWARE_COMPLETION_NAME;
  }
};
} // end anonymous namespace

char AlphaSoftwareCompletion::ID = 0;

INITIALIZE_PASS(AlphaSoftwareCompletion, "alpha-software-completion",
                ALPHA_SOFTWARE_COMPLETION_NAME, false, false)

FunctionPass *llvm::createAlphaSoftwareCompletion() {
  return new AlphaSoftwareCompletion();
}
