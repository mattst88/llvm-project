//===-- AlphaSplitBranchPairs.cpp - Keep branch pairs apart after jumps ---===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// After a JMP, JSR or RET is mispredicted, an EV7 mispredicts the conditional
// branches of the next aligned octaword that holds two of them, almost every
// time, whatever the branches' history.  On an ES47 a never-taken BNE and an
// always-taken BEQ sharing an octaword after a trapping JMP both miss 99-100%
// at any distance up to 128 instructions, and cost about ten cycles each.
// One instruction between them that moves the second branch into the next
// octaword makes both predict perfectly, and so does a lone branch.
//
// Returns mispredict whenever the callee ran a CALL_PAL (any TLS access is an
// rduniq), indirect calls and computed jumps whenever the target changes.
// Pad the code that follows those -- the return point of a call, the blocks a
// JMP can reach and the entry of a function whose address escapes -- so that
// no aligned octaword in it holds two conditional branches.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "AlphaInstrInfo.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-split-branch-pairs"
#define ALPHA_SPLIT_BRANCH_PAIRS_NAME                                          \
  "Alpha keep branch pairs out of one octaword after indirect jumps"

STATISTIC(NumPads, "Number of unops inserted to split branch pairs");

static cl::opt<bool> EnablePairSplit(
    "alpha-octaword-branch-split", cl::Hidden, cl::init(true),
    cl::desc("Keep two conditional branches out of one octaword in the code "
             "that follows a call or an indirect jump"));

static cl::opt<unsigned> PairSplitWindow(
    "alpha-octaword-branch-split-window", cl::Hidden, cl::init(8),
    cl::desc("Octawords past a call or jump target to keep free of branch "
             "pairs"));

namespace {
class AlphaSplitBranchPairs : public MachineFunctionPass {
public:
  static char ID;
  AlphaSplitBranchPairs() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override;

  StringRef getPassName() const override {
    return ALPHA_SPLIT_BRANCH_PAIRS_NAME;
  }

private:
  const TargetInstrInfo *TII = nullptr;
  // The offset of each instruction of the blocks laid out before Next, and
  // the offset Next would start at were it not aligned.
  DenseMap<const MachineInstr *, uint64_t> Offset;
  MachineFunction::iterator Next;
  uint64_t NextOff = 0;

  uint64_t getOffset(const MachineInstr &MI);
  void padBefore(MachineInstr &MI, unsigned Pads);
  bool splitOnePair(MachineFunction &MF, MachineBasicBlock::iterator Start);
};
} // end anonymous namespace

char AlphaSplitBranchPairs::ID = 0;

INITIALIZE_PASS(AlphaSplitBranchPairs, DEBUG_TYPE,
                ALPHA_SPLIT_BRANCH_PAIRS_NAME, false, false)

FunctionPass *llvm::createAlphaSplitBranchPairs() {
  return new AlphaSplitBranchPairs();
}

// The scan moves forward, so compute offsets only as far as it has got: a pad
// then changes those of a few blocks and not of the rest of the function.
uint64_t AlphaSplitBranchPairs::getOffset(const MachineInstr &MI) {
  for (;;) {
    if (auto It = Offset.find(&MI); It != Offset.end())
      return It->second;
    assert(Next != MI.getMF()->end() && "instruction not in the function");
    NextOff = alignTo(NextOff, Next->getAlignment());
    for (MachineInstr &I : Next->instrs()) {
      if (I.isBundledWithPred())
        continue;
      Offset[&I] = NextOff;
      NextOff += TII->getInstSizeInBytes(I);
    }
    ++Next;
  }
}

// Insert Pads unops before MI, and forget the offsets this changes.
void AlphaSplitBranchPairs::padBefore(MachineInstr &MI, unsigned Pads) {
  MachineBasicBlock *MBB = MI.getParent();
  uint64_t Start = getOffset(*MBB->instr_begin());
  for (MachineFunction::iterator B = MBB->getIterator(); B != Next; ++B)
    for (MachineInstr &I : B->instrs())
      Offset.erase(&I);
  Next = MBB->getIterator();
  NextOff = Start;
  for (unsigned K = 0; K != Pads; ++K)
    BuildMI(*MBB, MI, MI.getDebugLoc(), TII->get(Alpha::UNOP));
  NumPads += Pads;
}

// Walk the code laid out after Start, through fall-throughs, for the window.
// Pad before the first conditional branch that shares an octaword with an
// earlier one; return whether anything was inserted.
bool AlphaSplitBranchPairs::splitOnePair(MachineFunction &MF,
                                         MachineBasicBlock::iterator Start) {
  MachineBasicBlock *MBB = Start->getParent();
  MachineBasicBlock::iterator I = Start;
  uint64_t First = getOffset(*Start) / 16;
  uint64_t PrevBranchOW = ~0ULL;
  for (;;) {
    for (; I != MBB->instr_end(); ++I) {
      if (I->isBundledWithPred() || I->isDebugInstr() ||
          TII->getInstSizeInBytes(*I) == 0)
        continue;
      uint64_t Off = getOffset(*I);
      if (Off / 16 >= First + PairSplitWindow)
        return false;
      if (&*I != &*Start && I->isCall())
        return false;
      if (I->isConditionalBranch()) {
        if (Off / 16 == PrevBranchOW) {
          padBefore(*I, (16 - Off % 16) / 4);
          return true;
        }
        PrevBranchOW = Off / 16;
      }
      if (I->isBarrier() || I->isIndirectBranch())
        return false;
    }
    if (!MBB->canFallThrough())
      return false;
    MachineFunction::iterator Next = std::next(MBB->getIterator());
    if (Next == MF.end())
      return false;
    MBB = &*Next;
    I = MBB->instr_begin();
  }
}

bool AlphaSplitBranchPairs::runOnMachineFunction(MachineFunction &MF) {
  if (!EnablePairSplit || MF.getFunction().hasOptSize() ||
      MF.getPreferredAlignment() < Align(16))
    return false;
  TII = MF.getSubtarget().getInstrInfo();
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : MBB)
      if (MI.isInlineAsm())
        return false;

  // Branch relaxation has already run, so the unops must not push a branch out
  // of range.  A conditional branch is padded at most once, by at most three of
  // them, and a pad can move a block's alignment padding.  Leave a function
  // alone if with all of that it could be longer than a branch reaches.
  uint64_t MaxSize = 0;
  for (const MachineBasicBlock &MBB : MF) {
    MaxSize += MBB.getAlignment().value() - 1;
    for (const MachineInstr &MI : MBB) {
      MaxSize += TII->getInstSizeInBytes(MI);
      if (MI.isConditionalBranch())
        MaxSize += 12;
    }
  }
  if (!TII->isBranchOffsetInRange(Alpha::BR, MaxSize))
    return false;

  // The scan starts: the instruction after each call that returns here, every
  // block a JMP can reach, and the entry when the function may be called
  // through a pointer.  Only unops are inserted, so these stay valid.
  SmallPtrSet<MachineBasicBlock *, 16> Targets;
  if (const MachineJumpTableInfo *MJTI = MF.getJumpTableInfo())
    for (const MachineJumpTableEntry &JTE : MJTI->getJumpTables())
      Targets.insert_range(JTE.MBBs);
  SmallVector<MachineInstr *, 32> Starts;
  for (MachineBasicBlock &MBB : MF) {
    if (MBB.empty())
      continue;
    if (Targets.contains(&MBB) || MBB.hasAddressTaken() ||
        (MBB.isEntryBlock() && MF.getFunction().hasAddressTaken()))
      Starts.push_back(&*MBB.instr_begin());
    for (MachineBasicBlock::iterator I = MBB.begin(); I != MBB.end(); ++I) {
      if (!I->isCall() || I->isReturn() || I->isBarrier())
        continue;
      MachineBasicBlock::iterator N = std::next(I);
      if (N != MBB.end())
        Starts.push_back(&*N);
    }
  }

  // In layout order, split every pair in each start's window.  A pair that a
  // later insertion creates behind an earlier start is left.
  bool Changed = false;
  Offset.clear();
  Next = MF.begin();
  NextOff = 0;
  for (MachineInstr *S : Starts)
    for (unsigned K = 0; K != 64 && splitOnePair(MF, S->getIterator()); ++K)
      Changed = true;
  return Changed;
}
