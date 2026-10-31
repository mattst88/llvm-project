//===-- PARISCDivPolarity.cpp - Keep divides at opposite polarity ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The PA-8000 line has two divide/square-root units, each unpipelined, and each
// takes instructions of one polarity: the parity of the instruction's slot in
// the ALU queue, which holds everything but loads and stores.  Two divides run
// together only at opposite polarity.  On a PA-8900 a loop of one independent
// fdiv runs at 15.4 cycles a divide when its length in ALU queue slots is odd,
// so that the polarity flips every iteration, and 30.8 when it is even.
//
// So a divide after another in a block should be an odd number of slots after
// it, and a loop that is one block should come back to its first divide at the
// opposite polarity to its last.  A nop fixes either (Holler, "Compiler
// Optimizations for the PA-8000", section 3.6, describes the same thing in HP's
// compilers).
//
// The count needs the delay slots filled, but a nop added after branch
// relaxation could put a branch out of range.  So the pass runs twice: before
// relaxation it reserves a nop ahead of each divide, and after the delay slots
// are filled it deletes those it does not need.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-div-polarity"

namespace {

// MIFlag on a reserved nop, which nothing else sets on a nop.
const MachineInstr::MIFlag Reserved = MachineInstr::NoMerge;

bool isDivide(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case PARISC::FDIV_SGL:
  case PARISC::FDIV_DBL:
  case PARISC::FDIV_SGL_E:
  case PARISC::FDIV_DBL_E:
  case PARISC::FSQRT_SGL:
  case PARISC::FSQRT_DBL:
  case PARISC::FSQRT_SGL_E:
  case PARISC::FSQRT_DBL_E:
    return true;
  default:
    return false;
  }
}

// ALU queue slots MI takes: none for a load or store, and with a delay slot
// the printer will fill, one for the nop.
unsigned aluSlots(const MachineInstr &MI) {
  if (MI.isMetaInstruction() || MI.isBundle())
    return 0;
  if ((MI.mayLoad() || MI.mayStore()) && !MI.isCall())
    return 0;
  return PARISC::hasDelaySlot(MI) && !MI.isBundledWithSucc() ? 2 : 1;
}

class PARISCDivPolarity : public MachineFunctionPass {
  bool Reserve;

public:
  static char ID;
  explicit PARISCDivPolarity(bool Reserve)
      : MachineFunctionPass(ID), Reserve(Reserve) {}

  StringRef getPassName() const override { return "PA-RISC divide polarity"; }
  bool runOnMachineFunction(MachineFunction &MF) override;
};

char PARISCDivPolarity::ID = 0;

bool PARISCDivPolarity::runOnMachineFunction(MachineFunction &MF) {
  const auto &ST = MF.getSubtarget<PARISCSubtarget>();
  if (!ST.hasPA20Insns() || MF.getFunction().hasOptSize())
    return false;
  const TargetInstrInfo &TII = *ST.getInstrInfo();
  bool Changed = false;

  for (MachineBasicBlock &MBB : MF) {
    if (Reserve) {
      for (MachineInstr &MI : MBB)
        if (isDivide(MI)) {
          BuildMI(MBB, MI, MI.getDebugLoc(), TII.get(PARISC::NOP))
              .setMIFlag(Reserved);
          Changed = true;
        }
      continue;
    }

    // Walk the block, deciding each reserved nop but the first by the
    // polarity of the divide after it.
    unsigned Slot = 0, Divides = 0, LastDivide = 0;
    MachineInstr *First = nullptr;
    SmallVector<MachineInstr *, 4> Dead;
    for (MachineInstr &MI : MBB.instrs()) {
      if (MI.getOpcode() == PARISC::NOP && MI.getFlag(Reserved) &&
          !MI.isBundled()) {
        if (!Divides && !First)
          First = &MI;
        else if (Divides && (Slot ^ LastDivide) & 1)
          Dead.push_back(&MI); // already at the opposite polarity
        else if (Divides)
          ++Slot;
        else
          Dead.push_back(&MI);
        continue;
      }
      if (isDivide(MI)) {
        LastDivide = Slot;
        ++Divides;
      }
      Slot += aluSlots(MI);
    }
    // Round a loop, the next first divide has to differ from the last, which
    // takes a length of the same parity as the number of divides.
    bool Loop = MBB.isSuccessor(&MBB);
    if (First && (!Loop || !Divides || ((Slot ^ Divides) & 1) == 0))
      Dead.push_back(First);
    for (MachineInstr *MI : Dead) {
      MI->eraseFromParent();
      Changed = true;
    }
  }
  return Changed;
}

} // end anonymous namespace

FunctionPass *llvm::createPARISCDivPolarityPass(bool Reserve) {
  return new PARISCDivPolarity(Reserve);
}
