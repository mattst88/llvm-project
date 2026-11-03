//===-- AlphaRedundantSpillStore.cpp - Drop stores of a slot's own value --===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A value that lives in a spill slot across a computed-goto interpreter's
// dispatch (CPython's frame pointer) is spilled again in the dispatch block,
// where its register allocator's interval starts.  Once tail duplication has
// copied that block into a handler that reloaded the value from the same slot
// a few instructions before, the handler stores the slot's own contents back
// into it on every pass.  Stack slot coloring removes such a store only when
// it directly follows its reload, and it runs before tail duplication.
//
// After everything that moves code, drop a store to a spill slot of a
// register that still holds what an earlier load in the same block read from
// that slot.
//
// The same knowledge forwards a reload: a value spilled just after its
// definition and reloaded into another register a few instructions later
// (an argument for a call, say) is read back before the store has retired,
// and the EV6 replays the load.  Copy the register instead.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "AlphaInstrInfo.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/PseudoSourceValue.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-redundant-spill-store"
#define ALPHA_REDUNDANT_SPILL_STORE_NAME "Alpha redundant spill store removal"

STATISTIC(NumRemoved, "Stores of a spill slot's own value removed");
STATISTIC(NumForwarded, "Reloads of a spill slot replaced by a copy");

static cl::opt<bool>
    EnableRedundantSpillStore("alpha-enable-redundant-spill-store", cl::Hidden,
                              cl::init(true),
                              cl::desc("Remove stores of a spill slot's own "
                                       "value after tail duplication"));

namespace {
class AlphaRedundantSpillStore : public MachineFunctionPass {
public:
  static char ID;
  AlphaRedundantSpillStore() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override;

  StringRef getPassName() const override {
    return ALPHA_REDUNDANT_SPILL_STORE_NAME;
  }

  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setNoVRegs();
  }
};

// A whole-register access to a spill slot: ldq/ldt/stq/stt REG, OFF(BASE)
// with one memoperand naming the slot.
struct SlotAccess {
  Register Reg, Base;
  int64_t Offset;
  int FI;
  MachineInstr *MI;
};
} // end anonymous namespace

char AlphaRedundantSpillStore::ID = 0;

INITIALIZE_PASS(AlphaRedundantSpillStore, "alpha-redundant-spill-store",
                ALPHA_REDUNDANT_SPILL_STORE_NAME, false, false)

static bool isFP(unsigned Opc) { return Opc == Alpha::LDT || Opc == Alpha::STT; }

static bool getSlotAccess(const MachineInstr &MI, const MachineFrameInfo &MFI,
                          SlotAccess &A) {
  switch (MI.getOpcode()) {
  case Alpha::LDQ:
  case Alpha::LDT:
  case Alpha::STQ:
  case Alpha::STT:
    break;
  default:
    return false;
  }
  if (!MI.hasOneMemOperand() || MI.getNumOperands() < 3 ||
      !MI.getOperand(0).isReg() || !MI.getOperand(1).isReg() ||
      !MI.getOperand(2).isImm())
    return false;
  const MachineMemOperand *MMO = *MI.memoperands_begin();
  if (MMO->isVolatile() || MMO->isAtomic() || MMO->getSize() != 8)
    return false;
  const auto *PSV =
      dyn_cast_or_null<FixedStackPseudoSourceValue>(MMO->getPseudoValue());
  if (!PSV || !MFI.isSpillSlotObjectIndex(PSV->getFrameIndex()))
    return false;
  A = {MI.getOperand(0).getReg(), MI.getOperand(1).getReg(),
       MI.getOperand(2).getImm(), PSV->getFrameIndex(),
       const_cast<MachineInstr *>(&MI)};
  return true;
}

bool AlphaRedundantSpillStore::runOnMachineFunction(MachineFunction &MF) {
  if (!EnableRedundantSpillStore || skipFunction(MF.getFunction()))
    return false;
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
  bool Changed = false;

  for (MachineBasicBlock &MBB : MF) {
    // Registers known to hold a spill slot's contents, and where.
    SmallVector<SlotAccess, 8> Known;
    for (MachineInstr &MI : make_early_inc_range(MBB)) {
      if (MI.isDebugInstr())
        continue;
      SlotAccess A;
      bool IsSlot = getSlotAccess(MI, MFI, A);
      if (IsSlot && MI.mayStore()) {
        auto It = find_if(Known, [&](const SlotAccess &K) {
          return K.Reg == A.Reg && K.Base == A.Base && K.Offset == A.Offset &&
                 K.FI == A.FI;
        });
        if (It != Known.end()) {
          LLVM_DEBUG(dbgs() << "Removing " << MI);
          MI.eraseFromParent();
          ++NumRemoved;
          Changed = true;
          continue;
        }
      }
      if (IsSlot && MI.mayLoad()) {
        // A reload from a slot whose value a register of the same class still
        // holds becomes a copy, or goes if it is that register.
        auto It = find_if(Known, [&](const SlotAccess &K) {
          return K.Base == A.Base && K.Offset == A.Offset && K.FI == A.FI &&
                 isFP(K.MI->getOpcode()) == isFP(MI.getOpcode());
        });
        if (It != Known.end()) {
          Register Src = It->Reg;
          // The register is read again: an earlier use no longer kills it.
          for (MachineInstr &Between : make_range(It->MI->getIterator(),
                                                  MI.getIterator()))
            Between.clearRegisterKills(Src, TRI);
          if (Src != A.Reg)
            TII->copyPhysReg(MBB, MI.getIterator(), MI.getDebugLoc(), A.Reg,
                             Src, /*KillSrc=*/false);
          LLVM_DEBUG(dbgs() << "Forwarding " << MI);
          MI.eraseFromParent();
          ++NumForwarded;
          Changed = true;
          // The copy redefines the destination.
          erase_if(Known, [&](const SlotAccess &E) {
            return E.Reg != Src && (TRI->regsOverlap(E.Reg, A.Reg) ||
                                    TRI->regsOverlap(E.Base, A.Reg));
          });
          continue;
        }
      }
      // Anything else that may write memory could write the slot, unless
      // what it writes is known and is another spill slot.
      if (MI.mayStore() || MI.hasUnmodeledSideEffects() || MI.isCall()) {
        if (IsSlot)
          erase_if(Known, [&](const SlotAccess &K) { return K.FI == A.FI; });
        else if (MI.mayStore() || MI.hasUnmodeledSideEffects())
          Known.clear();
      }
      // A register redefined no longer holds the slot's value, and a base
      // redefined no longer addresses the slot.
      erase_if(Known, [&](const SlotAccess &K) {
        return MI.modifiesRegister(K.Reg, TRI) ||
               MI.modifiesRegister(K.Base, TRI);
      });
      if (IsSlot) {
        // The register now holds the slot's value: loaded from it or just
        // stored into it.
        erase_if(Known, [&](const SlotAccess &K) { return K.FI == A.FI; });
        if (!MI.modifiesRegister(A.Base, TRI))
          Known.push_back(A);
      }
    }
  }
  return Changed;
}

FunctionPass *llvm::createAlphaRedundantSpillStore() {
  return new AlphaRedundantSpillStore();
}
