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
// the ALU queue, which holds everything but loads and stores, though their
// base updates take a slot.  Two divides run together only at opposite
// polarity.  On a PA-8900 a loop of one independent fdiv runs at 15.4 cycles a
// divide when its length in ALU queue slots is odd, so that the polarity flips
// every iteration, and 30.8 when it is even.
//
// So a divide after another in a block should be an odd number of slots after
// it, and a loop that is one block, if its divides take one polarity more than
// the other, should be an odd number of slots long.  A nop fixes either
// (Holler, "Compiler Optimizations for the PA-8000", section 3.6, describes the
// same thing in HP's compilers).
//
// A loop whose divides all take the result of another, round the back edge,
// is the exception.  They run one at a time, so the nop only costs: dropping it
// took 2.4% off seidel2d.  One divide taking another's result is not enough:
// nbody's fdiv follows its fsqrt, but overlaps the next iteration's, and
// letting that take the pair's polarity cost 17%.  In a block that is not a
// loop there is no next iteration, so a divide taking the result of the divide
// before it needs no nop: that took 0.9% off bh.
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
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"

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

// Whether MI, a load or store, writes its base register: a def tied to the
// base, as code generation's ,ma and ,mb forms have.
bool isBaseModify(const MachineInstr &MI) {
  for (unsigned I = 0, E = MI.getNumOperands(); I != E; ++I)
    if (MI.getOperand(I).isReg() && MI.getOperand(I).isDef() &&
        MI.isRegTiedToUseOperand(I))
      return true;
  return false;
}

// ALU queue slots MI takes: none for a load or store, but one for a base
// update, FP or integer, load or store (an fldd,ma 40(r9) in spectral-norm's
// loop moved its last divide to the other unit, which held it 31 cycles on a
// PA-8900), and with a delay slot the printer will fill, one for the nop.
unsigned aluSlots(const MachineInstr &MI) {
  if (MI.isMetaInstruction() || MI.isBundle())
    return 0;
  if ((MI.mayLoad() || MI.mayStore()) && !MI.isCall())
    return isBaseModify(MI);
  return PARISC::hasDelaySlot(MI) && !MI.isBundledWithSucc() ? 2 : 1;
}

// Whether the divides of a loop MBB all take the result of another, so that
// they run one at a time.  Memory is not followed: a load's result and a
// post-incremented pointer carry no taint, and the store data of a modifying
// fstd,ma must not reach its pointer.
bool dividesAreSerial(const MachineBasicBlock &MBB,
                      const TargetRegisterInfo &TRI) {
  if (!MBB.isSuccessor(&MBB))
    return false;
  SmallPtrSet<const MachineInstr *, 4> Dependent;
  unsigned Divides = 0;
  BitVector Tainted(TRI.getNumRegUnits());
  auto Walk = [&] {
    for (const MachineInstr &MI : MBB.instrs()) {
      if (MI.isBundle())
        continue;
      bool Uses = false;
      if (!MI.mayLoadOrStore())
        for (const MachineOperand &MO : MI.operands())
          if (MO.isReg() && MO.getReg().isPhysical() && MO.isUse())
            for (MCRegUnit U : TRI.regunits(MO.getReg().asMCReg()))
              Uses |= Tainted.test(static_cast<unsigned>(U));
      if (isDivide(MI) && Uses)
        Dependent.insert(&MI);
      for (const MachineOperand &MO : MI.operands())
        if (MO.isReg() && MO.getReg().isPhysical() && MO.isDef())
          for (MCRegUnit U : TRI.regunits(MO.getReg().asMCReg()))
            Tainted[static_cast<unsigned>(U)] = Uses || isDivide(MI);
    }
  };
  Walk();
  Walk();
  for (const MachineInstr &MI : MBB.instrs())
    Divides += !MI.isBundle() && isDivide(MI);
  return Divides && Dependent.size() == Divides;
}

// The divides of MBB that take the result of the divide before them, and so
// start only once it has finished.
void findWaitingDivides(const MachineBasicBlock &MBB,
                        const TargetRegisterInfo &TRI,
                        SmallPtrSetImpl<const MachineInstr *> &Waiting) {
  BitVector Tainted(TRI.getNumRegUnits());
  for (const MachineInstr &MI : MBB.instrs()) {
    if (MI.isBundle())
      continue;
    bool Uses = false;
    if (!MI.mayLoadOrStore())
      for (const MachineOperand &MO : MI.operands())
        if (MO.isReg() && MO.getReg().isPhysical() && MO.isUse())
          for (MCRegUnit U : TRI.regunits(MO.getReg().asMCReg()))
            Uses |= Tainted.test(static_cast<unsigned>(U));
    if (isDivide(MI)) {
      if (Uses)
        Waiting.insert(&MI);
      Tainted.reset();
    }
    for (const MachineOperand &MO : MI.operands())
      if (MO.isReg() && MO.getReg().isPhysical() && MO.isDef())
        for (MCRegUnit U : TRI.regunits(MO.getReg().asMCReg()))
          Tainted[static_cast<unsigned>(U)] = Uses || isDivide(MI);
  }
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
  const TargetRegisterInfo &TRI = *ST.getRegisterInfo();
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
    bool Serial = dividesAreSerial(MBB, TRI);
    SmallPtrSet<const MachineInstr *, 4> Waiting;
    if (!MBB.isSuccessor(&MBB))
      findWaitingDivides(MBB, TRI, Waiting);
    unsigned Slot = 0, Divides = 0, LastDivide = 0;
    MachineInstr *First = nullptr;
    SmallVector<MachineInstr *, 4> Dead;
    for (MachineInstr &MI : MBB.instrs()) {
      if (MI.getOpcode() == PARISC::NOP && MI.getFlag(Reserved) &&
          !MI.isBundled()) {
        auto Next = std::find_if(std::next(MI.getIterator()),
                                 MBB.instr_end(), [](const MachineInstr &I) {
                                   return isDivide(I);
                                 });
        if (Serial || (Next != MBB.instr_end() && Waiting.count(&*Next)))
          Dead.push_back(&MI);
        else if (!Divides && !First)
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
    // takes a length of the same parity as the number of divides.  That holds
    // even when the divides split evenly between the units: spectral-norm's
    // eight independent divides, four of each polarity, ran 0.4 cycles an
    // iteration faster on a PA-8900 with the nop than without it.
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
