//===-- PARISCDelaySlotFiller.cpp - PARISC delay-slot filler --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Every PA-RISC call and (non-nullified) branch is followed by a delay-slot
// instruction that executes before control transfers.  Without this pass the
// AsmPrinter fills every slot with a NOP.  This pass instead moves a real
// instruction into the slot and bundles it with the branch (so it is not a
// stray non-terminator after the terminator and the AsmPrinter emits it in
// place of the NOP).  Two strategies:
//   * predecessor: move a hazard-free earlier instruction forward into the
//   slot;
//   * successor + nullify: for a forward conditional branch whose fall-through
//     block is entered only from here, pull that block's first instruction into
//     the slot and set the ,n bit -- taken skips it, not-taken runs it;
//   * target: copy the target's first instruction into the slot and branch
//     past it.  A backward branch's ,n bit nullifies the slot when not taken; a
//     forward branch's slot runs both ways, so the fall-through must not see it;
//   * fall-through: move the first instruction of a block entered only from
//     here into the slot when what it writes is dead at the target, for a slot
//     nothing else would fill.
//
// It runs after branch relaxation, at pre-emit.  A fill never changes the
// function's size (a real instruction replaces the NOP), so relaxation stays
// valid.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineInstrBundle.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-delay-slot-filler"

STATISTIC(FilledSlots, "Number of delay slots filled");

// Leaving every delay slot a nop is correct, only slower, which makes this the
// first thing to try when a fault looks like an instruction landed on the
// wrong side of a branch.  Sparc keeps the same switch for the same reason.
static cl::opt<bool>
    DisableDelaySlotFiller("disable-parisc-delay-filler", cl::Hidden,
                           cl::init(false),
                           cl::desc("Fill PA-RISC delay slots with nops"));

static cl::opt<bool> BranchInSlot(
    "parisc-branch-in-slot", cl::Hidden, cl::init(true),
    cl::desc("Move a conditional branch that a forward conditional branch "
             "falls through to into its nullified delay slot"));

namespace {
class PARISCDelaySlotFiller : public MachineFunctionPass {
public:
  static char ID;
  PARISCDelaySlotFiller() : MachineFunctionPass(ID) {}

  StringRef getPassName() const override { return "PARISC delay-slot filler"; }

  bool runOnMachineFunction(MachineFunction &MF) override;

  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().set(
        MachineFunctionProperties::Property::NoVRegs);
  }

private:
  const TargetRegisterInfo *TRI = nullptr;
  const PARISCInstrInfo *TII = nullptr;

  bool needsDelaySlot(const MachineInstr &MI) const;
  bool isMovable(const MachineInstr &MI, bool ForReturn) const;
  bool isStealable(const MachineInstr &MI) const;
  unsigned nullifyCost(const MachineInstr &MI) const;
  bool worthNullifying(const MachineInstr &MI, const MachineBasicBlock &MBB,
                       const MachineBasicBlock &Skipped) const;
  bool trySuccessorNullifyFill(
      MachineBasicBlock &MBB, MachineBasicBlock::instr_iterator MI,
      const DenseMap<const MachineBasicBlock *, unsigned> &Pos) const;
  bool tryBranchNullifyFill(
      MachineBasicBlock &MBB, MachineBasicBlock::instr_iterator MI,
      const DenseMap<const MachineBasicBlock *, unsigned> &Pos) const;
  // Blocks' layout positions, and those split by a target fill.
  struct SlotState {
    DenseMap<const MachineBasicBlock *, unsigned> Pos;
    DenseMap<MachineBasicBlock *, MachineBasicBlock *> Split;
  };
  bool tryBranchInSlotFill(MachineBasicBlock &MBB, SlotState &State) const;
  MachineBasicBlock *splitAfter(MachineBasicBlock *Target, MachineInstr &A,
                                SlotState &State) const;
  bool isSpeculable(const MachineInstr &A, const MachineBasicBlock &FT) const;
  bool tryFallThroughFill(MachineBasicBlock &MBB,
                          MachineBasicBlock::instr_iterator MI) const;
  bool tryTargetFill(MachineInstr &MI, SlotState &State) const;
  void collectRegs(const MachineInstr &MI, SmallVectorImpl<Register> &Defs,
                   SmallVectorImpl<Register> &Uses) const;
  bool overlaps(ArrayRef<Register> A, ArrayRef<Register> B) const;
  MachineBasicBlock::instr_iterator
  findCandidate(MachineBasicBlock &MBB, MachineBasicBlock::instr_iterator Slot,
                bool ForReturn) const;
  void moveIntoSlot(MachineBasicBlock &MBB, MachineInstr &Cand,
                    MachineBasicBlock::instr_iterator Slot) const;
};
} // end anonymous namespace

char PARISCDelaySlotFiller::ID = 0;

// Map a conditional-branch opcode to its nullified (comb,n or cmpb,*<c>,n)
// variant, or 0.
static unsigned nullifiedComb(unsigned Opc) {
  switch (Opc) {
  case PARISC::COMB_EQ:
    return PARISC::COMB_N_EQ;
  case PARISC::COMB_NE:
    return PARISC::COMB_N_NE;
  case PARISC::COMB_LT:
    return PARISC::COMB_N_LT;
  case PARISC::COMB_LE:
    return PARISC::COMB_N_LE;
  case PARISC::COMB_ULT:
    return PARISC::COMB_N_ULT;
  case PARISC::COMB_ULE:
    return PARISC::COMB_N_ULE;
  case PARISC::COMB_GE:
    return PARISC::COMB_N_GE;
  case PARISC::COMB_GT:
    return PARISC::COMB_N_GT;
  case PARISC::COMB_UGE:
    return PARISC::COMB_N_UGE;
  case PARISC::COMB_UGT:
    return PARISC::COMB_N_UGT;
  case PARISC::CMPB_D_EQ:
    return PARISC::CMPB_D_EQ_N;
  case PARISC::CMPB_D_NE:
    return PARISC::CMPB_D_NE_N;
  case PARISC::CMPB_D_LT:
    return PARISC::CMPB_D_LT_N;
  case PARISC::CMPB_D_LE:
    return PARISC::CMPB_D_LE_N;
  case PARISC::CMPB_D_ULT:
    return PARISC::CMPB_D_ULT_N;
  case PARISC::CMPB_D_ULE:
    return PARISC::CMPB_D_ULE_N;
  case PARISC::CMPB_D_GE:
    return PARISC::CMPB_D_GE_N;
  case PARISC::CMPB_D_GT:
    return PARISC::CMPB_D_GT_N;
  case PARISC::CMPB_D_UGE:
    return PARISC::CMPB_D_UGE_N;
  case PARISC::CMPB_D_UGT:
    return PARISC::CMPB_D_UGT_N;
  default:
    return 0;
  }
}

// A conditional branch one word long (its size counts its slot as well): comb,
// cmpb, cmpib, addib, nullified or not.
static bool isOneWordCondBranch(unsigned Opc) {
  if (nullifiedComb(Opc) || PARISC::isCompareImmBranch(Opc) ||
      PARISC::isAddImmBranch(Opc))
    return true;
  switch (Opc) {
  case PARISC::COMB_N_EQ:
  case PARISC::COMB_N_NE:
  case PARISC::COMB_N_LT:
  case PARISC::COMB_N_LE:
  case PARISC::COMB_N_ULT:
  case PARISC::COMB_N_ULE:
  case PARISC::COMB_N_GE:
  case PARISC::COMB_N_GT:
  case PARISC::COMB_N_UGE:
  case PARISC::COMB_N_UGT:
  case PARISC::CMPB_D_EQ_N:
  case PARISC::CMPB_D_NE_N:
  case PARISC::CMPB_D_LT_N:
  case PARISC::CMPB_D_LE_N:
  case PARISC::CMPB_D_ULT_N:
  case PARISC::CMPB_D_ULE_N:
  case PARISC::CMPB_D_GE_N:
  case PARISC::CMPB_D_GT_N:
  case PARISC::CMPB_D_UGE_N:
  case PARISC::CMPB_D_UGT_N:
    return true;
  default:
    return false;
  }
}

// $$dyncall millicode carries a mandatory "copy %r31,%r2" in its slot, which
// the AsmPrinter emits; never touch it.
static bool isDyncall(const MachineInstr &MI) {
  return MI.getOpcode() == PARISC::BL_MILLICODE && MI.getNumOperands() > 0 &&
         MI.getOperand(0).isSymbol() &&
         StringRef(MI.getOperand(0).getSymbolName()) == "$$dyncall";
}

static bool isFPBranch(const MachineInstr &MI) {
  return MI.getOpcode() == PARISC::FTESTBR ||
         MI.getOpcode() == PARISC::FCMPBR32 ||
         MI.getOpcode() == PARISC::FCMPBR64;
}

bool PARISCDelaySlotFiller::needsDelaySlot(const MachineInstr &MI) const {
  // Mirror the AsmPrinter: calls and non-barrier branches synthesize a NOP.
  // FTESTBR and FCMPBR have a slot of their own, in their expansion; the main
  // loop fills it.
  if (isFPBranch(MI))
    return false;
  // CALLR_LONG owns its delay slot: the AsmPrinter emits the %dp switch
  // (ldd 24(desc),%r27) there so the callee runs with its own data pointer.
  if (MI.getOpcode() == PARISC::CALLR_LONG)
    return false;
  return PARISC::hasDelaySlot(MI) && !isDyncall(MI);
}

bool PARISCDelaySlotFiller::isMovable(const MachineInstr &MI,
                                      bool ForReturn) const {
  if (MI.isCall() || MI.isBranch() || MI.isReturn() || MI.isInlineAsm() ||
      MI.isPseudo() || MI.isTerminator() || MI.hasUnmodeledSideEffects())
    return false;
  // Frame setup/destroy carry CFI meaning tied to their position; leave them.
  // The epilogue emits no CFI, though, so its stack pop may go in the slot of
  // the return it precedes, which is where gcc puts it.
  if (MI.getFlag(MachineInstr::FrameSetup) ||
      (MI.getFlag(MachineInstr::FrameDestroy) && !ForReturn))
    return false;
  // An attached label (e.g. an __ex_table fault anchor, or a section-relative
  // reference) is tied to the instruction's position -- do not relocate it.
  if (MI.getPreInstrSymbol() || MI.getPostInstrSymbol())
    return false;
  // A load or store may fill a slot, as gcc's do: a fault there reports the
  // slot's own address, and an __ex_table anchor is an attached label, refused
  // above.  One that is volatile, atomic or has no memory operand to say
  // otherwise stays where it is.  findCandidate keeps it from passing another
  // memory instruction.
  if (MI.mayLoadOrStore() && MI.hasOrderedMemoryRef())
    return false;
  // Only a single real 4-byte instruction fits a delay slot.
  if (TII->getInstSizeInBytes(MI) != 4)
    return false;
  return true;
}

void PARISCDelaySlotFiller::collectRegs(const MachineInstr &MI,
                                        SmallVectorImpl<Register> &Defs,
                                        SmallVectorImpl<Register> &Uses) const {
  for (const MachineOperand &MO : MI.operands()) {
    if (!MO.isReg() || !MO.getReg())
      continue;
    if (MO.isDef())
      Defs.push_back(MO.getReg());
    else
      Uses.push_back(MO.getReg());
  }
}

bool PARISCDelaySlotFiller::overlaps(ArrayRef<Register> A,
                                     ArrayRef<Register> B) const {
  for (Register RA : A)
    for (Register RB : B)
      if (TRI->regsOverlap(RA, RB))
        return true;
  return false;
}

// Search backward from the delay-slot branch for the nearest instruction that
// can be moved forward into the slot: it must be independent of the branch and
// of every instruction it would move past.  A return's slot runs before the
// caller sees anything, so the only register a return candidate must leave
// alone is the %r2 the return jumps through.
MachineBasicBlock::instr_iterator
PARISCDelaySlotFiller::findCandidate(MachineBasicBlock &MBB,
                                     MachineBasicBlock::instr_iterator Slot,
                                     bool ForReturn) const {
  SmallVector<Register, 4> SlotDefs, SlotUses;
  if (ForReturn)
    SlotUses.push_back(PARISC::R2);
  else
    collectRegs(*Slot, SlotDefs, SlotUses);
  // A call's implicit uses are its arguments, %dp and the argument pointer,
  // which the callee reads after the slot has run; the slot may set them, as
  // gcc's argument setup does.  The one call that reads an implicit use itself
  // ($$dyncall's %r22) keeps its own slot.
  if (Slot->isCall()) {
    SlotUses.clear();
    for (const MachineOperand &MO : Slot->operands())
      if (MO.isReg() && MO.getReg() && MO.isUse() && !MO.isImplicit())
        SlotUses.push_back(MO.getReg());
  }
  // A call's def of the linkage register is the callee leaving its own
  // there, which happens after the slot has run; the slot may still save or
  // restore the caller's.  A far call's expansion loads the callee's %r19
  // before its bve,l, though, so there it stays.
  bool FarCall = PARISC::isFarCall(Slot->getOpcode());
  if (Slot->isCall() && !FarCall)
    llvm::erase(SlotDefs,
                MBB.getParent()->getSubtarget<PARISCSubtarget>().isWide()
                    ? PARISC::R27
                    : PARISC::R19);
  // Nor does a call move %sp before the callee runs: the def the
  // SelectionDAG gives it stands for the call frame, so the slot may read %sp
  // (to set the argument pointer or a return buffer), though not write it.
  if (Slot->isCall() && is_contained(SlotDefs, PARISC::R30)) {
    llvm::erase(SlotDefs, PARISC::R30);
    SlotUses.push_back(PARISC::R30);
  }
  // The other implicit defs the call lowering adds are the callee's results,
  // which it writes after the slot has run; the slot may still read a value
  // from those registers, as an argument copied out of a previous call's
  // result does.  The defs the instruction itself declares are what the
  // branch or its expansion writes, the link register among them, and stay.
  if (Slot->isCall())
    for (const MachineOperand &MO : Slot->operands())
      if (MO.isReg() && MO.getReg() && MO.isDef() && MO.isImplicit() &&
          MO.getReg() != PARISC::R30 &&
          !is_contained(Slot->getDesc().implicit_defs(), MO.getReg()))
        llvm::erase(SlotDefs, MO.getReg());
  // A far call's slot runs after its whole expansion: the plabel load through
  // %dp, the function pointer it reads from %r22 and the descriptor loads.
  // Its defs are all the registers that expansion writes.  Neither a load nor
  // a store goes there: a store stays on its side of the descriptor loads,
  // which may read what it writes, and a load there made python 0.4% slower on
  // a PA-8900 than leaving it where it was.
  if (FarCall) {
    SlotUses.push_back(PARISC::R22);
    SlotUses.push_back(PARISC::R27);
  }

  // Registers defined/used by the instructions between the candidate and the
  // slot; a candidate may not conflict with any of them.
  SmallVector<Register, 16> BetweenRegs;
  // Whether a load or store lies between the candidate and the slot.
  bool MemBetween = false;

  unsigned Limit = 10; // keep the scan (and code growth) bounded
  MachineBasicBlock::instr_iterator I = Slot;
  while (I != MBB.instr_begin() && Limit) {
    --I;
    // A nop here is one divide polarity reserved, which it has to find where
    // it put it: filling the slot with it gains nothing, and crossing it is
    // safe.
    if (I->isDebugInstr() || I->getOpcode() == PARISC::NOP)
      continue;
    // Stop at any instruction already bundled into an earlier branch's delay
    // slot: such a bundle wraps a (barrier) call, and stealing its slot
    // instruction would both cross the call and leave the earlier bundle
    // malformed (its header keeps the moved instruction's def/use flags but
    // loses the instruction, so the AsmPrinter drops it).
    if (I->isBundledWithPred() || I->isBundledWithSucc())
      break;
    --Limit;
    if (!isMovable(*I, ForReturn)) {
      // Stop at anything whose position is meaningful and cannot be crossed:
      // control flow, side effects, CFI (frame-state PC), attached labels,
      // frame setup/destroy, inline asm, and other pseudos.
      if (I->isCall() || I->isBranch() || I->isReturn() || I->isTerminator() ||
          I->hasUnmodeledSideEffects() || I->isCFIInstruction() ||
          I->isInlineAsm() || I->getPreInstrSymbol() ||
          I->getPostInstrSymbol() || I->getFlag(MachineInstr::FrameSetup) ||
          (I->getFlag(MachineInstr::FrameDestroy) && !ForReturn) ||
          TII->getInstSizeInBytes(*I) != 4)
        break;
      // A plain memory instruction (not relocatable into a slot itself) may
      // still be hopped over: moving a register-only candidate past it does not
      // change memory ordering.  Record its registers as a barrier.
      SmallVector<Register, 4> D, U;
      collectRegs(*I, D, U);
      BetweenRegs.append(D.begin(), D.end());
      BetweenRegs.append(U.begin(), U.end());
      MemBetween |= I->mayLoadOrStore();
      continue;
    }

    SmallVector<Register, 4> Defs, Uses;
    collectRegs(*I, Defs, Uses);

    // Hazard with the branch: A.defs must not meet B.uses/B.defs; A.uses must
    // not meet B.defs.
    bool Hazard = overlaps(Defs, SlotUses) || overlaps(Defs, SlotDefs) ||
                  overlaps(Uses, SlotDefs);
    // Hazard with the instructions it would move past.
    Hazard |= overlaps(Defs, BetweenRegs) || overlaps(Uses, BetweenRegs);
    // Memory instructions keep their order among themselves.
    Hazard |= I->mayLoadOrStore() && MemBetween;
    Hazard |= FarCall && I->mayLoadOrStore();

    if (!Hazard)
      return I;

    BetweenRegs.append(Defs.begin(), Defs.end());
    BetweenRegs.append(Uses.begin(), Uses.end());
    MemBetween |= I->mayLoadOrStore();
  }
  return MBB.instr_end();
}

// Move Cand, which findCandidate chose from before Slot, into Slot's delay
// slot.  It then runs after Slot, past the DBG_VALUEs between them: one that
// describes what Cand writes would describe the register before Cand writes
// it.  A copy's source still holds the value there, since findCandidate lets
// nothing in between write it; anything else has no location until the slot
// has run.  After a call's bundle, what Cand wrote holds the value again if
// the call preserves it, so describe it there as before.
void PARISCDelaySlotFiller::moveIntoSlot(
    MachineBasicBlock &MBB, MachineInstr &Cand,
    MachineBasicBlock::instr_iterator Slot) const {
  MachineFunction &MF = *MBB.getParent();
  std::optional<DestSourcePair> Copy = TII->isCopyInstr(Cand);
  SmallVector<MachineInstr *, 2> After;
  for (MachineInstr &DV : make_range(std::next(Cand.getIterator()), Slot)) {
    if (!DV.isDebugValue())
      continue;
    // A later DBG_VALUE of the same variable supersedes an earlier one.
    DebugVariable Var(DV.getDebugVariable(), DV.getDebugExpression(),
                      DV.getDebugLoc()->getInlinedAt());
    llvm::erase_if(After, [&](MachineInstr *Prev) {
      if (DebugVariable(Prev->getDebugVariable(), Prev->getDebugExpression(),
                        Prev->getDebugLoc()->getInlinedAt()) == Var) {
        MF.deleteMachineInstr(Prev);
        return true;
      }
      return false;
    });
    MachineInstr *Clone = nullptr;
    for (MachineOperand &MO : DV.debug_operands()) {
      if (!MO.isReg() || !MO.getReg() ||
          !Cand.modifiesRegister(MO.getReg(), TRI))
        continue;
      if (!Clone && Slot->isCall() && !Slot->isTerminator() &&
          !Slot->modifiesRegister(MO.getReg(), TRI))
        After.push_back(Clone = MF.CloneMachineInstr(&DV));
      if (Copy && MO.getReg() == Copy->Destination->getReg())
        MO.setReg(Copy->Source->getReg());
      else
        DV.setDebugValueUndef();
    }
  }
  Cand.removeFromParent();
  MBB.insertAfter(Slot, &Cand);
  finalizeBundle(MBB, Slot, std::next(Cand.getIterator()));
  MachineBasicBlock::instr_iterator End = std::next(Cand.getIterator());
  for (MachineInstr *DV : After)
    MBB.insert(End, DV);
}

// Can this instruction be the fall-through block's first instruction that we
// pull into a nullified delay slot?  Unlike isMovable, memory instructions ARE
// allowed here: the instruction is not reordered relative to anything -- it
// just runs in the slot on the not-taken path exactly as it did as FT's first
// instruction -- so there is no ordering or trap-PC change.
bool PARISCDelaySlotFiller::isStealable(const MachineInstr &MI) const {
  if (MI.isCall() || MI.isBranch() || MI.isReturn() || MI.isTerminator() ||
      MI.isInlineAsm() || MI.isPseudo() || MI.isCFIInstruction() ||
      MI.hasUnmodeledSideEffects())
    return false;
  if (MI.getFlag(MachineInstr::FrameSetup) ||
      MI.getFlag(MachineInstr::FrameDestroy))
    return false;
  if (MI.getPreInstrSymbol() || MI.getPostInstrSymbol())
    return false;
  if (TII->getInstSizeInBytes(MI) != 4)
    return false;
  return true;
}

// What nullifying MI costs on the PA-8900 when the slot is skipped, in tenths
// of a cycle.  ldo, ldi, ldil, the shift-merge operations, stores and nop cost
// nothing; add,l and the logical operations pass an operand along; anything
// that writes the carry bits, loads and FP operations cost a good deal more.
unsigned PARISCDelaySlotFiller::nullifyCost(const MachineInstr &MI) const {
  if (MI.mayLoad())
    return 40;
  if (MI.mayStore())
    return 0;
  for (const MachineOperand &MO : MI.all_defs()) {
    Register R = MO.getReg();
    if (R == PARISC::CARRY)
      return 30;
    if (PARISC::FPR64RegClass.contains(R) ||
        PARISC::FPR32LRRegClass.contains(R))
      return 43;
  }
  switch (MI.getOpcode()) {
  case PARISC::ADDL:
  case PARISC::ADDL64:
  case PARISC::OR:
  case PARISC::OR64:
  case PARISC::XOR:
  case PARISC::XOR64:
  case PARISC::AND:
  case PARISC::AND64:
  case PARISC::ANDCM:
  case PARISC::UADDCM:
  case PARISC::SHLADD_L:
  case PARISC::SHLADD_L64:
  case PARISC::ADDIL:
    return 12;
  default:
    return 0;
  }
}

// A copy nullified in a slot is `ldo 0(src), dst`: a PA-8900 nullifies an ldo
// for nothing, and an or for a little over a cycle.
static void makeCopyFreeToNullify(MachineInstr &MI, MachineFunction &MF,
                                  const TargetInstrInfo *TII) {
  if (MI.getOpcode() != PARISC::COPY_I32)
    return;
  MI.setDesc(TII->get(PARISC::LDO));
  MI.addOperand(MF, MachineOperand::CreateImm(0));
}

// Is it worth putting MI in the slot of Br, nullified when Br goes to Skipped?
// A filled slot saves 0.8 cycles over a nop on the path that runs it, but
// probabilities here are static guesses: asking for half of that took 1.4% off
// sqlite and did not move the rest of the suite.
bool PARISCDelaySlotFiller::worthNullifying(
    const MachineInstr &MI, const MachineBasicBlock &MBB,
    const MachineBasicBlock &Skipped) const {
  auto Succ = find(MBB.successors(), &Skipped);
  if (Succ == MBB.succ_end())
    return false;
  BranchProbability P = MBB.getSuccProbability(Succ);
  return P.scale(nullifyCost(MI)) <= P.getCompl().scale(4);
}

// For a forward conditional branch whose not-taken (fall-through) successor is
// entered only from here, move that successor's first instruction into the
// delay slot and nullify the branch: taken skips it (we jump to the target),
// not-taken runs it and continues into the rest of the block.  Same semantics,
// and it reaches the common case the predecessor search cannot.
bool PARISCDelaySlotFiller::trySuccessorNullifyFill(
    MachineBasicBlock &MBB, MachineBasicBlock::instr_iterator MI,
    const DenseMap<const MachineBasicBlock *, unsigned> &Pos) const {
  // cmpib and addib carry their nullify completer as operand 3; comb and cmpb
  // have nullified twins.
  unsigned NOpc = nullifiedComb(MI->getOpcode());
  bool NullifyOperand = PARISC::isCompareImmBranch(MI->getOpcode()) ||
                        PARISC::isAddImmBranch(MI->getOpcode());
  if (!NOpc && !NullifyOperand)
    return false;
  // Must be the block's sole terminator so the fall-through is well defined.
  if (std::next(MI) != MBB.instr_end())
    return false;
  MachineBasicBlock *FT = MBB.getFallThrough();
  if (!FT || FT->pred_size() != 1)
    return false;
  // Only forward branches: comb,n nullifies the slot when the branch is taken.
  MachineBasicBlock *Target = MI->getOperand(2).getMBB();
  auto PMBB = Pos.find(&MBB), PT = Pos.find(Target);
  if (PMBB == Pos.end() || PT == Pos.end() || PT->second <= PMBB->second)
    return false;
  // Grab FT's first real instruction.
  MachineBasicBlock::instr_iterator A = FT->instr_begin();
  while (A != FT->instr_end() && A->isDebugInstr())
    ++A;
  if (A == FT->instr_end() || !isStealable(*A) ||
      !worthNullifying(*A, MBB, *Target))
    return false;
  // The target's first instruction may be able to run on both paths instead.
  // That saves 0.8 when the branch is taken and costs nothing when it is not,
  // which a slot nullified on the taken path must beat.
  MachineBasicBlock::instr_iterator T = Target->instr_begin();
  while (T != Target->instr_end() && T->isDebugInstr())
    ++T;
  if (T != Target->instr_end() && !T->isBundled() && isStealable(*T) &&
      isSpeculable(*T, *FT)) {
    BranchProbability P =
        MBB.getSuccProbability(find(MBB.successors(), Target));
    if (P.getCompl().scale(8) < P.scale(nullifyCost(*A) + 8))
      return false;
  }

  if (NOpc)
    MI->setDesc(TII->get(NOpc));
  else
    MI->getOperand(3).setImm(1);
  MachineInstr *AMI = &*A;
  makeCopyFreeToNullify(*AMI, *MBB.getParent(), TII);
  // The instruction now runs (on the not-taken path) in MBB, so any register it
  // defines is defined in MBB and live into FT -- record that so liveness stays
  // consistent.  A dead definition is not live out of anywhere, and saying it
  // is makes the verifier look for a definition that reaches; the carry bit an
  // ordinary add writes and nothing reads arrives here that way.
  for (const MachineOperand &MO : AMI->operands())
    if (MO.isReg() && MO.isDef() && !MO.isDead() && MO.getReg() &&
        MO.getReg().isPhysical() && !FT->isLiveIn(MO.getReg()))
      FT->addLiveIn(MO.getReg());
  // A register the instruction killed as FT's first is still among FT's
  // live-ins, so it must now stay live past the branch out of MBB.
  AMI->clearKillInfo();
  AMI->removeFromParent();
  MBB.insertAfter(MI, AMI);
  // Bundle the slot instruction with the branch so it is not a stray
  // non-terminator after the terminator (which the machine verifier rejects).
  finalizeBundle(MBB, MI, std::next(AMI->getIterator()));
  return true;
}

// For a forward conditional branch followed by an unconditional one, which is
// what branch relaxation leaves of an out-of-range conditional branch, put the
// b,n in the delay slot and nullify the branch, as gcc's comb,n .+12; b: taken
// skips it, not-taken runs it.
bool PARISCDelaySlotFiller::tryBranchNullifyFill(
    MachineBasicBlock &MBB, MachineBasicBlock::instr_iterator MI,
    const DenseMap<const MachineBasicBlock *, unsigned> &Pos) const {
  unsigned NOpc = nullifiedComb(MI->getOpcode());
  bool NullifyOperand = PARISC::isCompareImmBranch(MI->getOpcode()) ||
                        PARISC::isAddImmBranch(MI->getOpcode());
  if (!NOpc && !NullifyOperand)
    return false;
  MachineBasicBlock::instr_iterator Br = std::next(MI);
  if (Br == MBB.instr_end() || Br->getOpcode() != PARISC::BRANCH ||
      std::next(Br) != MBB.instr_end())
    return false;
  MachineBasicBlock *Target = MI->getOperand(2).getMBB();
  auto PMBB = Pos.find(&MBB), PT = Pos.find(Target);
  if (PMBB == Pos.end() || PT == Pos.end() || PT->second <= PMBB->second)
    return false;

  if (NOpc)
    MI->setDesc(TII->get(NOpc));
  else
    MI->getOperand(3).setImm(1);
  finalizeBundle(MBB, MI, MBB.instr_end());
  return true;
}

// A forward conditional branch whose slot is still empty, falling through into
// a block that is only a conditional branch (with its slot, and perhaps a b
// after it) entered from nowhere else: move that block into the slot and
// nullify the first branch, as in
//   cmpb,= a,b,L1 ; nop ; cmpb,<> c,d,L2 ; slot
// becoming
//   cmpb,=,n a,b,L1 ; cmpb,<> c,d,L2 ; slot
// Not taken, the second branch runs where it did, a cycle earlier; taken, it
// is nullified.  On a PA-8900 that saves half a cycle when the first branch
// falls through and costs a quarter when it is taken (calib/hw/ldst g26), and
// one word either way.  The block goes, and the branch's own successors become
// this block's.  Nothing grows, so no branch goes out of range.
bool PARISCDelaySlotFiller::tryBranchInSlotFill(MachineBasicBlock &MBB,
                                                SlotState &State) const {
  if (MBB.empty())
    return false;
  MachineBasicBlock::instr_iterator MI = std::prev(MBB.instr_end());
  if (MI->isBundled() || !needsDelaySlot(*MI))
    return false;
  unsigned NOpc = nullifiedComb(MI->getOpcode());
  bool NullifyOperand = PARISC::isCompareImmBranch(MI->getOpcode()) ||
                        PARISC::isAddImmBranch(MI->getOpcode());
  if (!NOpc && !NullifyOperand)
    return false;
  MachineBasicBlock *FT = MBB.getFallThrough();
  MachineBasicBlock *Target = MI->getOperand(2).getMBB();
  if (!FT || FT == Target || FT->pred_size() != 1 || FT->isEHPad() ||
      FT->hasAddressTaken() || FT->isInlineAsmBrIndirectTarget())
    return false;
  auto PMBB = State.Pos.find(&MBB), PT = State.Pos.find(Target);
  if (PMBB == State.Pos.end() || PT == State.Pos.end() ||
      PT->second <= PMBB->second)
    return false;
  // Taken more than two times in three, the quarter cycle lost outweighs the
  // half saved.
  auto TSucc = find(MBB.successors(), Target);
  if (TSucc == MBB.succ_end())
    return false;
  BranchProbability P = MBB.getSuccProbability(TSucc);
  if (P > BranchProbability(2, 3))
    return false;

  // FT: debug instructions, then the conditional branch with whatever fills
  // its slot, then nothing but terminators.
  MachineBasicBlock::instr_iterator I = FT->instr_begin();
  while (I != FT->instr_end() && I->isDebugInstr())
    ++I;
  if (I == FT->instr_end())
    return false;
  MachineBasicBlock::instr_iterator Inner = I->isBundle() ? std::next(I) : I;
  if (Inner == FT->instr_end() || !isOneWordCondBranch(Inner->getOpcode()) ||
      Inner->getPreInstrSymbol() || Inner->getPostInstrSymbol())
    return false;
  for (MachineInstr &R : make_range(I, FT->instr_end()))
    if (!R.isTerminator() && !R.isInsideBundle() && !R.isBundle())
      return false;

  // Take the branch's group out of its bundle, if it has one.
  SmallVector<MachineInstr *, 3> Group;
  if (I->isBundle()) {
    MachineInstr *Header = &*I;
    for (MachineBasicBlock::instr_iterator J = std::next(I);
         J != FT->instr_end() && J->isInsideBundle(); ++J)
      Group.push_back(&*J);
    for (MachineInstr *G : Group)
      G->unbundleFromPred();
    Header->eraseFromParent();
  } else {
    Group.push_back(&*Inner);
  }
  MachineFunction &MF = *MBB.getParent();
  // An empty slot of the inner branch gets its nop now, inside the bundle.
  if (Group.size() == 1) {
    MachineInstr *Nop =
        BuildMI(MF, Inner->getDebugLoc(), TII->get(PARISC::NOP));
    FT->insertAfter(Inner, Nop);
    Group.push_back(Nop);
  }
  // DBG_VALUEs at FT's entry have nowhere to go: before the branch they would
  // also cover the taken path.
  while (FT->instr_begin() != Group.front()->getIterator() &&
         FT->instr_begin()->isDebugInstr())
    FT->instr_begin()->eraseFromParent();

  if (NOpc)
    MI->setDesc(TII->get(NOpc));
  else
    MI->getOperand(3).setImm(1);
  MBB.splice(MBB.instr_end(), FT, FT->instr_begin(), FT->instr_end());
  finalizeBundle(MBB, MI, std::next(Group.back()->getIterator()));

  // FT's successors are MBB's now, in FT's share of MBB's probability.
  auto FSucc = find(MBB.successors(), FT);
  bool Probs =
      MBB.hasSuccessorProbabilities() && FT->hasSuccessorProbabilities();
  BranchProbability PF =
      Probs ? MBB.getSuccProbability(FSucc) : BranchProbability::getUnknown();
  MBB.removeSuccessor(FSucc);
  for (auto S = FT->succ_begin(); S != FT->succ_end(); ++S) {
    BranchProbability Q =
        Probs ? FT->getSuccProbability(S) : BranchProbability::getUnknown();
    auto Old = find(MBB.successors(), *S);
    if (Old == MBB.succ_end()) {
      if (Probs)
        MBB.addSuccessor(*S, PF * Q);
      else
        MBB.addSuccessorWithoutProb(*S);
    } else if (Probs) {
      MBB.setSuccProbability(Old, MBB.getSuccProbability(Old) + PF * Q);
    }
  }
  while (!FT->succ_empty())
    FT->removeSuccessor(FT->succ_begin());
  State.Pos.erase(FT);
  FT->eraseFromParent();
  return true;
}

// Split Target after its first instruction A, if it has not been, and return
// the block holding the rest, for a branch to go past A.
MachineBasicBlock *
PARISCDelaySlotFiller::splitAfter(MachineBasicBlock *Target, MachineInstr &A,
                                  SlotState &State) const {
  MachineBasicBlock *&Rest = State.Split[Target];
  if (Rest)
    return Rest;
  MachineFunction &MF = *Target->getParent();
  Rest = MF.CreateMachineBasicBlock(Target->getBasicBlock());
  MF.insert(std::next(Target->getIterator()), Rest);
  Rest->splice(Rest->end(), Target, std::next(A.getIterator()),
               Target->instr_end());
  Rest->transferSuccessors(Target);
  Target->addSuccessorWithoutProb(Rest);
  // What A killed may live on through a branch whose slot holds the copy.
  A.clearKillInfo();
  for (const auto &LI : Target->liveins())
    Rest->addLiveIn(LI);
  for (const MachineOperand &MO : A.operands())
    if (MO.isReg() && MO.isDef() && !MO.isDead() && MO.getReg())
      Rest->addLiveIn(MO.getReg());
  Rest->sortUniqueLiveIns();
  State.Pos[Rest] = State.Pos[Target];
  return Rest;
}

// fcpy, fabs, fneg and fnegabs only move bits: they signal no exception, even
// for a signaling NaN, and read nothing but their operand.
static bool isFPMove(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case PARISC::FCPY_SGL:
  case PARISC::FCPY_DBL:
  case PARISC::FABS_SGL:
  case PARISC::FABS_DBL:
  case PARISC::FNEG_SGL:
  case PARISC::FNEG_DBL:
  case PARISC::FNEGABS_SGL:
  case PARISC::FNEGABS_DBL:
    return true;
  default:
    return false;
  }
}

// Can a copy of A run in the slot of a branch not taken?  It must do nothing
// the fall-through could see: an integer computation or an FP move, no memory,
// with what it writes dead there.
bool PARISCDelaySlotFiller::isSpeculable(const MachineInstr &A,
                                         const MachineBasicBlock &FT) const {
  if (A.mayLoadOrStore())
    return false;
  const MachineRegisterInfo &MRI = FT.getParent()->getRegInfo();
  bool FPMove = isFPMove(A);
  for (const MachineOperand &MO : A.operands()) {
    if (!MO.isReg() || !MO.getReg())
      continue;
    if (!PARISC::GPRCRegClass.contains(MO.getReg()) && MO.isUse() && !FPMove)
      return false;
    if (!MO.isDef())
      continue;
    if (MRI.isReserved(MO.getReg()))
      return false;
    for (MCRegAliasIterator AI(MO.getReg(), TRI, true); AI.isValid(); ++AI)
      if (FT.isLiveIn(*AI))
        return false;
  }
  return true;
}

// Move the first instruction of the fall-through into the slot of a conditional
// branch, whichever way it points, if the taken path cannot tell.  Going either
// way the slot does work or does no harm, where a nullified one costs the
// taken path; an interpreter's range check, taken never, has this shape.
bool PARISCDelaySlotFiller::tryFallThroughFill(
    MachineBasicBlock &MBB, MachineBasicBlock::instr_iterator MI) const {
  if (!MI->isConditionalBranch() || std::next(MI) != MBB.instr_end() ||
      MBB.succ_size() != 2)
    return false;
  MachineBasicBlock *FT = MBB.getFallThrough();
  if (!FT || FT->pred_size() != 1)
    return false;
  MachineBasicBlock *Target = *MBB.succ_begin();
  if (Target == FT)
    Target = *std::next(MBB.succ_begin());
  // On a path that takes the branch it is work thrown away, which competes for
  // a launch as a nop does not.
  if (MBB.getSuccProbability(find(MBB.successors(), Target)) >=
      BranchProbability(1, 2))
    return false;
  MachineBasicBlock::instr_iterator A = FT->instr_begin();
  while (A != FT->instr_end() && A->isDebugInstr())
    ++A;
  if (A == FT->instr_end() || A->isBundled() || !isStealable(*A) ||
      !isSpeculable(*A, *Target))
    return false;
  MachineInstr *AMI = &*A;
  for (const MachineOperand &MO : AMI->operands())
    if (MO.isReg() && MO.isDef() && !MO.isDead() && MO.getReg() &&
        MO.getReg().isPhysical() && !FT->isLiveIn(MO.getReg()))
      FT->addLiveIn(MO.getReg());
  // What it read may be live into the target.
  AMI->clearKillInfo();
  AMI->removeFromParent();
  MBB.insertAfter(MI, AMI);
  finalizeBundle(MBB, MI, std::next(AMI->getIterator()));
  return true;
}

// Fill the empty slot of a conditional branch with the first instruction of its
// target, and aim the branch past that instruction.  Backward, the ,n bit
// nullifies the slot when the branch is not taken, so any instruction will do,
// and gcc does the same.  Forward, the slot has to run on both paths, and the
// instruction has to be speculable.  The target splits after the instruction it
// gave, for the label; other ways in are unchanged.
bool PARISCDelaySlotFiller::tryTargetFill(MachineInstr &MI,
                                          SlotState &State) const {
  unsigned NOpc = nullifiedComb(MI.getOpcode());
  bool NullifyOperand = PARISC::isCompareImmBranch(MI.getOpcode()) ||
                        PARISC::isAddImmBranch(MI.getOpcode());
  bool Uncond = MI.getOpcode() == PARISC::BRANCH;
  if (!NOpc && !NullifyOperand && !Uncond)
    return false;
  MachineBasicBlock *MBB = MI.getParent();
  if (std::next(MI.getIterator()) != MBB->instr_end())
    return false;
  unsigned TargetOp = Uncond ? 0 : 2;
  MachineBasicBlock *Target = MI.getOperand(TargetOp).getMBB();
  auto PMBB = State.Pos.find(MBB), PT = State.Pos.find(Target);
  if (PMBB == State.Pos.end() || PT == State.Pos.end())
    return false;
  bool Backward = PT->second <= PMBB->second;

  MachineBasicBlock::instr_iterator A = Target->instr_begin();
  while (A != Target->instr_end() && A->isDebugInstr())
    ++A;
  if (A == Target->instr_end() || A->isBundled() || !isStealable(*A) ||
      &*A == &MI)
    return false;
  MachineBasicBlock *FT = MBB->getFallThrough();
  if (Uncond) {
    // The slot runs whenever the branch does.
  } else if (!Backward) {
    if (!FT || !isSpeculable(*A, *FT))
      return false;
  } else if (FT && !worthNullifying(*A, *MBB, *FT)) {
    return false;
  } else if (A->mayLoad() && FT) {
    // A nullified load is not free: 4 cycles on the PA-8900, 7 when its target
    // is read next.  A backward branch that falls into a use of the register is
    // often a range check that is never taken, as in an interpreter's dispatch.
    for (const MachineOperand &MO : A->all_defs())
      for (MCRegAliasIterator AI(MO.getReg(), TRI, true); AI.isValid(); ++AI)
        if (FT->isLiveIn(*AI))
          return false;
  }

  MachineFunction &MF = *MBB->getParent();
  MachineBasicBlock *Rest = splitAfter(Target, *A, State);
  // The split may have taken the branch with it.
  MBB = MI.getParent();
  MachineInstr *Copy = MF.CloneMachineInstr(&*A);
  if (Uncond) {
    MI.setDesc(TII->get(PARISC::BRANCH_NN));
  } else if (Backward) {
    if (NOpc)
      MI.setDesc(TII->get(NOpc));
    else
      MI.getOperand(3).setImm(1);
    makeCopyFreeToNullify(*Copy, MF, TII);
  }
  MI.getOperand(TargetOp).setMBB(Rest);
  MBB->replaceSuccessor(Target, Rest);
  MBB->insertAfter(MI.getIterator(), Copy);
  finalizeBundle(*MBB, MI.getIterator(), std::next(Copy->getIterator()));
  return true;
}

bool PARISCDelaySlotFiller::runOnMachineFunction(MachineFunction &MF) {
  if (DisableDelaySlotFiller)
    return false;

  const PARISCSubtarget &ST = MF.getSubtarget<PARISCSubtarget>();
  TII = ST.getInstrInfo();
  TRI = ST.getRegisterInfo();

  // Layout position of each block, for forward/backward branch detection.
  DenseMap<const MachineBasicBlock *, unsigned> Pos;
  unsigned Idx = 0;
  for (MachineBasicBlock &MBB : MF)
    Pos[&MBB] = Idx++;

  bool Changed = false;
  for (MachineBasicBlock &MBB : MF) {
    for (MachineBasicBlock::instr_iterator I = MBB.instr_begin(),
                                           E = MBB.instr_end();
         I != E;) {
      MachineBasicBlock::instr_iterator MI = I++;

      // A return is emitted nullified (bv,n / bve,n); when something can go
      // in its slot, switch to the form that executes the slot instead.
      if (MI->getOpcode() == PARISC::RET || MI->getOpcode() == PARISC::RET64) {
        if (std::next(MI) != MBB.instr_end())
          continue;
        MachineBasicBlock::instr_iterator Cand = findCandidate(MBB, MI, true);
        if (Cand == MBB.instr_end())
          continue;
        MI->setDesc(TII->get(MI->getOpcode() == PARISC::RET
                                 ? PARISC::RET_NODE
                                 : PARISC::RET64_NODE));
        MachineInstr *CandMI = &*Cand;
        // The return's implicit uses of the value it returns would now read
        // ahead of the slot that defines it; the caller sees the slot's
        // result, so drop them.
        for (unsigned OpI = MI->getNumOperands(); OpI-- > 0;) {
          const MachineOperand &MO = MI->getOperand(OpI);
          if (MO.isReg() && MO.isImplicit() && MO.isUse() &&
              CandMI->modifiesRegister(MO.getReg(), TRI))
            MI->removeOperand(OpI);
        }
        moveIntoSlot(MBB, *CandMI, MI);
        ++FilledSlots;
        Changed = true;
        continue;
      }

      // An unconditional branch and an FP branch have a slot that nothing
      // nullifies, so an earlier instruction can go there as into a comb's.
      // A b in the slot of a comb,n is already where it belongs.
      if (MF.getTarget().getOptLevel() != CodeGenOptLevel::None &&
          (MI->getOpcode() == PARISC::BRANCH || isFPBranch(*MI)) &&
          !MI->isBundled()) {
        if (std::next(MI) != MBB.instr_end() &&
            (std::next(MI)->getOpcode() != PARISC::BRANCH ||
             std::next(MI, 2) != MBB.instr_end()))
          continue;
        MachineBasicBlock::instr_iterator Cand = findCandidate(MBB, MI, false);
        if (Cand == MBB.instr_end())
          continue;
        if (MI->getOpcode() == PARISC::BRANCH)
          MI->setDesc(TII->get(PARISC::BRANCH_NN));
        moveIntoSlot(MBB, *Cand, MI);
        ++FilledSlots;
        Changed = true;
        continue;
      }

      if (!needsDelaySlot(*MI))
        continue;

      if (tryBranchNullifyFill(MBB, MI, Pos)) {
        ++FilledSlots;
        Changed = true;
        continue;
      }

      // Pull the fall-through successor's first instruction into a nullified
      // slot, unless an earlier instruction can go there: that one saves a nop
      // on both paths, and nothing is ever nullified.
      bool Earlier = std::next(MI) == MBB.instr_end() &&
                     findCandidate(MBB, MI, false) != MBB.instr_end();
      if (!Earlier && trySuccessorNullifyFill(MBB, MI, Pos)) {
        ++FilledSlots;
        Changed = true;
        continue;
      }

      // Fallback: move a hazard-free earlier instruction forward into the slot.
      // The slot runs whether or not the branch is taken, so a conditional
      // branch followed by a b,n is filled as one that ends its block: the
      // bundle keeps the moved instruction off the b,n.
      if (MI->isTerminator() && std::next(MI) != MBB.instr_end() &&
          (std::next(MI)->getOpcode() != PARISC::BRANCH ||
           std::next(MI, 2) != MBB.instr_end()))
        continue;
      MachineBasicBlock::instr_iterator Cand = findCandidate(MBB, MI, false);
      if (Cand == MBB.instr_end())
        continue;
      MachineInstr *CandMI = &*Cand;
      // Likewise a call's implicit uses of the arguments the slot sets: the
      // callee reads them after the slot.
      if (MI->isCall())
        for (unsigned OpI = MI->getNumOperands(); OpI-- > 0;) {
          const MachineOperand &MO = MI->getOperand(OpI);
          if (MO.isReg() && MO.isImplicit() && MO.isUse() &&
              CandMI->modifiesRegister(MO.getReg(), TRI))
            MI->removeOperand(OpI);
        }
      // DwarfDebug reads the slot only of a call that says it has one; what
      // it would say of any other call's arguments could be wrong.
      if (MI->isCandidateForAdditionalCallInfo() && !MI->hasDelaySlot())
        MF.eraseAdditionalCallInfo(&*MI);
      moveIntoSlot(MBB, *CandMI, MI);
      ++FilledSlots;
      Changed = true;
    }

  }

  // Conditional branches still empty.  Collected first, as filling one splits
  // blocks.  An FP branch is an ftest that nullifies a b, not the slot after
  // it, so its slot runs on both paths, as a forward comb's does.
  if (MF.getTarget().getOptLevel() != CodeGenOptLevel::None) {
    SmallVector<MachineInstr *, 16> Empty;
    for (MachineBasicBlock &MBB : MF)
      for (MachineInstr &MI : MBB.instrs())
        if ((needsDelaySlot(MI) || MI.getOpcode() == PARISC::BRANCH ||
             isFPBranch(MI)) &&
            !MI.isBundled())
          Empty.push_back(&MI);
    SlotState State;
    State.Pos = std::move(Pos);
    for (MachineInstr *MI : Empty)
      if (tryTargetFill(*MI, State) ||
          tryFallThroughFill(*MI->getParent(), MI->getIterator())) {
        ++FilledSlots;
        Changed = true;
      }
    // Last block first, so a chain of tests folds into one bundle: each block
    // taken is the one after the block being looked at.
    if (BranchInSlot) {
      SmallVector<MachineBasicBlock *, 32> Blocks;
      for (MachineBasicBlock &MBB : MF)
        Blocks.push_back(&MBB);
      for (MachineBasicBlock *MBB : reverse(Blocks))
        if (tryBranchInSlotFill(*MBB, State)) {
          ++FilledSlots;
          Changed = true;
        }
    }
  }

  // DwarfDebug reads the slot of a call that says it has one from the bundle,
  // and gives up on the function's call sites at one that is not bundled, so
  // give each slot left empty the NOP the AsmPrinter would have.
  for (MachineBasicBlock &MBB : MF)
    for (MachineBasicBlock::instr_iterator MI = MBB.instr_begin(),
                                           E = MBB.instr_end();
         MI != E; ++MI) {
      if (!MI->getDesc().hasDelaySlot() || MI->isBundledWithSucc())
        continue;
      MachineInstr *Nop = BuildMI(MF, MI->getDebugLoc(), TII->get(PARISC::NOP));
      MBB.insertAfter(MI, Nop);
      finalizeBundle(MBB, MI, std::next(Nop->getIterator()));
      Changed = true;
    }
  return Changed;
}

FunctionPass *llvm::createPARISCDelaySlotFillerPass() {
  return new PARISCDelaySlotFiller();
}
