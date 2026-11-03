//===-- PARISCHoistDispatchTable.cpp - One table address per interpreter --===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A computed-goto interpreter ends every handler in its own indirectbr through
// a table of label addresses: goto *targets[op].  The table's address is a
// load from the linkage table, and selection builds it again in each block
// that uses it.  The handlers branch to each other, a region with no loop
// header, so MachineLICM cannot hoist it and MachineCSE cannot share it: in
// CPython all 167 dispatches load it again (addil; ldw) on the way to the bv.
//
// Take the address once in the entry block.  A value used outside its block
// gets a virtual register, which the register allocator can keep (gcc keeps
// CPython's table in %r10) or spill.
//
// This runs after CodeGenPrepare, which would sink the no-op cast back into
// each user's block.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Operator.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-hoist-dispatch-table"

static cl::opt<bool>
    EnableHoistDispatchTable("parisc-enable-hoist-dispatch-table", cl::Hidden,
                             cl::init(true),
                             cl::desc("Take a computed-goto table's address "
                                      "once, in the entry block"));

namespace {
class PARISCHoistDispatchTable : public FunctionPass {
public:
  static char ID;
  PARISCHoistDispatchTable() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC hoist dispatch table address";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
  }
};
} // end anonymous namespace

char PARISCHoistDispatchTable::ID = 0;
INITIALIZE_PASS(PARISCHoistDispatchTable, DEBUG_TYPE,
                "PA-RISC hoist dispatch table address", false, false)

FunctionPass *llvm::createPARISCHoistDispatchTablePass() {
  return new PARISCHoistDispatchTable();
}

// The table a target address is loaded from: load (gep @T, ...) or load @T.
static GlobalVariable *getDispatchTable(Value *Addr) {
  auto *LI = dyn_cast<LoadInst>(Addr);
  if (!LI)
    return nullptr;
  Value *Ptr = LI->getPointerOperand();
  if (auto *GEP = dyn_cast<GEPOperator>(Ptr))
    Ptr = GEP->getPointerOperand();
  return dyn_cast<GlobalVariable>(Ptr);
}

bool PARISCHoistDispatchTable::runOnFunction(Function &F) {
  if (!EnableHoistDispatchTable || skipFunction(F))
    return false;

  // SimplifyCFG merges every indirectbr into one block that branches on a phi
  // of the targets, and the machine tail duplicator copies it back into the
  // handlers.
  SmallPtrSet<GlobalVariable *, 2> Tables;
  for (BasicBlock &BB : F) {
    auto *IB = dyn_cast<IndirectBrInst>(BB.getTerminator());
    if (!IB)
      continue;
    Value *Addr = IB->getAddress();
    if (auto *Phi = dyn_cast<PHINode>(Addr)) {
      for (Value *In : Phi->incoming_values())
        if (GlobalVariable *GV = getDispatchTable(In))
          Tables.insert(GV);
    } else if (GlobalVariable *GV = getDispatchTable(Addr)) {
      Tables.insert(GV);
    }
  }

  BasicBlock &Entry = F.getEntryBlock();
  bool Changed = false;
  for (GlobalVariable *GV : Tables) {
    // The instructions outside the entry block that use the table.
    // Even one block counts: it is usually the merged indirectgoto block, which
    // the tail duplicator copies into every handler.
    SmallVector<Use *, 16> Uses;
    for (Use &U : GV->uses()) {
      auto *I = dyn_cast<Instruction>(U.getUser());
      if (!I || I->getFunction() != &F || I->getParent() == &Entry ||
          isa<PHINode>(I))
        continue;
      Uses.push_back(&U);
    }
    if (Uses.empty())
      continue;
    auto *Base = new BitCastInst(GV, GV->getType(), GV->getName() + ".base",
                                 Entry.getFirstInsertionPt());
    for (Use *U : Uses)
      U->set(Base);
    Changed = true;
  }
  return Changed;
}
