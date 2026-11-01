//===-- PARISCExpandWordToFP.cpp - Expand moves of a word to an FP reg ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// There is no move from a general register to an FP register, only a store and
// a load, and a load of a word just stored waits for the store to retire.  A
// multiply's operands are moved as a pseudo with no memory effects, so that
// MachineLICM and MachineCSE can treat one as the computation it is: a constant
// or invariant multiplier stays in an FP register across a loop, and a value
// multiplied twice moves once.  With those passes done, give each move that is
// left its store and load before the scheduler, which runs multiplies side by
// side (PARISCMulBatch) and has to see them.  The operand of one multiply goes
// through a word of that multiply's product slot, which a multiply with nothing
// else on the stack can keep at -16(%sp) without a frame.  Anything else, a
// value that was hoisted or that several multiplies share, has a slot of its
// own.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/InitializePasses.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-expand-word-to-fp"

STATISTIC(NumExpanded, "Number of word moves to FP registers expanded");

namespace {
class PARISCExpandWordToFP : public MachineFunctionPass {
public:
  static char ID;
  PARISCExpandWordToFP() : MachineFunctionPass(ID) {}
  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override {
    return "PA-RISC word to FP register move expansion";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }
};
} // namespace

char PARISCExpandWordToFP::ID = 0;

// The word of the product slot that the move \p MI can pass through, as a slot
// and an offset, if it feeds only a multiply beside it.
static std::optional<std::pair<int, unsigned>>
productWord(const MachineInstr &MI, const MachineRegisterInfo &MRI) {
  Register Dst = MI.getOperand(0).getReg();
  if (!MRI.hasOneNonDBGUse(Dst))
    return std::nullopt;
  const MachineOperand &Use = *MRI.use_nodbg_begin(Dst);
  const MachineInstr &Mul = *Use.getParent();
  if (Mul.getOpcode() != PARISC::XMPYU || Mul.getParent() != MI.getParent())
    return std::nullopt;
  Register Prod = Mul.getOperand(0).getReg();
  for (const MachineInstr &User : MRI.use_nodbg_instructions(Prod))
    if (User.mayStore() && User.getParent() == MI.getParent() &&
        User.getNumOperands() > 1 && User.getOperand(1).isFI())
      return std::make_pair(User.getOperand(1).getIndex(),
                            Use.getOperandNo() == 1 ? 0u : 4u);
  return std::nullopt;
}

INITIALIZE_PASS(PARISCExpandWordToFP, DEBUG_TYPE,
                "PA-RISC word to FP register move expansion", false, false)

FunctionPass *llvm::createPARISCExpandWordToFPPass() {
  return new PARISCExpandWordToFP();
}

bool PARISCExpandWordToFP::runOnMachineFunction(MachineFunction &MF) {
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  const MachineRegisterInfo &MRI = MF.getRegInfo();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : llvm::make_early_inc_range(MBB)) {
      if (MI.getOpcode() != PARISC::PARISC_WORD_TO_FP)
        continue;
      int FI;
      unsigned Off = 0;
      if (auto Word = productWord(MI, MRI)) {
        std::tie(FI, Off) = *Word;
      } else {
        // Eight bytes, like the slots of the products it may come to share.
        FI = MFI.CreateSpillStackObject(8, Align(8));
        FuncInfo->addTransferFI(FI);
        FuncInfo->addMulFI(FI);
      }
      MachinePointerInfo PtrInfo =
          MachinePointerInfo::getFixedStack(MF, FI, Off);
      const DebugLoc &DL = MI.getDebugLoc();
      BuildMI(MBB, MI, DL, TII->get(PARISC::STW))
          .add(MI.getOperand(1))
          .addFrameIndex(FI)
          .addImm(Off)
          .addMemOperand(MF.getMachineMemOperand(
              PtrInfo, MachineMemOperand::MOStore, LLT::scalar(32), Align(4)));
      BuildMI(MBB, MI, DL, TII->get(PARISC::FLDW))
          .add(MI.getOperand(0))
          .addFrameIndex(FI)
          .addImm(Off)
          .addMemOperand(MF.getMachineMemOperand(
              PtrInfo, MachineMemOperand::MOLoad, LLT::scalar(32), Align(4)));
      MI.eraseFromParent();
      ++NumExpanded;
      Changed = true;
    }
  }
  return Changed;
}
