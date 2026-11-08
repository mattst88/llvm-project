//===-- PARISCMergeJumpTables.cpp - Share identical jump tables ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// PARISCReplicateDispatch gives every handler of an interpreter its own copy of
// the dispatch switch, and each copy is lowered to its own jump table with the
// same entries: lua's luaV_execute ends up with 76 identical 46-entry tables,
// 14KB of read-only data competing for the Dcache.  Point every user of a
// table at the first table with the same entries and drop the rest.
//
// This has to run after the last pass that edits the CFG.  Splitting a
// critical edge out of a jump-table block rewrites that block's table in place
// (MachineJumpTableInfo::ReplaceMBBInJumpTable), which would redirect every
// block sharing it.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineJumpTableInfo.h"
#include <map>

using namespace llvm;

#define PARISC_MERGE_JUMP_TABLES_NAME "PA-RISC merge identical jump tables"

namespace {
class PARISCMergeJumpTables : public MachineFunctionPass {
public:
  static char ID;
  PARISCMergeJumpTables() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    MachineJumpTableInfo *MJTI = MF.getJumpTableInfo();
    if (!MJTI || MJTI->getJumpTables().size() < 2)
      return false;

    const std::vector<MachineJumpTableEntry> &JTs = MJTI->getJumpTables();
    std::map<std::vector<MachineBasicBlock *>, unsigned> First;
    DenseMap<unsigned, unsigned> Replace;
    for (unsigned I = 0, E = JTs.size(); I != E; ++I) {
      if (JTs[I].MBBs.empty())
        continue;
      auto [It, New] = First.try_emplace(JTs[I].MBBs, I);
      if (!New && JTs[It->second].Hotness == JTs[I].Hotness)
        Replace[I] = It->second;
    }
    if (Replace.empty())
      return false;

    // Every instruction, not just every bundle: in static code the ldil of a
    // table's address may sit in a delay slot, apart from its ldo.
    for (MachineBasicBlock &MBB : MF)
      for (MachineInstr &MI : MBB.instrs())
        for (MachineOperand &MO : MI.operands())
          if (MO.isJTI())
            if (auto R = Replace.find(MO.getIndex()); R != Replace.end())
              MO.setIndex(R->second);
    for (auto [Dup, Kept] : Replace)
      MJTI->RemoveJumpTable(Dup);
    return true;
  }

  StringRef getPassName() const override {
    return PARISC_MERGE_JUMP_TABLES_NAME;
  }
};
} // end anonymous namespace

char PARISCMergeJumpTables::ID = 0;

INITIALIZE_PASS(PARISCMergeJumpTables, "parisc-merge-jump-tables",
                PARISC_MERGE_JUMP_TABLES_NAME, false, false)

FunctionPass *llvm::createPARISCMergeJumpTables() {
  return new PARISCMergeJumpTables();
}
