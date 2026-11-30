//===-- PARISCStoreOrder.cpp - Keep sub-word stores apart -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A sub-word store on the PA-8x00 waits for a store still going to its word
// (see PARISCSelectionDAGInfo.cpp).  Order the sub-word stores off one base so
// that the next is in another word.  Each store's value has to be held until
// its turn, so stores whose values are not all ready before the first go in
// doublewords, which takes eight registers at most, and the rest in quadwords.
//
// Separately, an integer stored to a stack slot and read back into an FP
// register costs more the closer the load follows the store: the conversion
// sequence stw;fldw takes other work from around it to run in between.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineScheduler.h"
#include "llvm/CodeGen/ScheduleDAGMutation.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

static cl::opt<unsigned> FPReloadDistance(
    "parisc-fp-reload-distance", cl::Hidden, cl::init(3),
    cl::desc("Instructions to put between an integer store and the FP load "
             "that reads it"));

static cl::opt<bool>
    LoadOrder("parisc-copy-load-order", cl::Hidden, cl::init(true),
              cl::desc("Load a copy's values in the order they are stored"));

namespace {
struct Store {
  SUnit *SU;
  int64_t Offset;
};

class StoreOrder : public ScheduleDAGMutation {
  void apply(ScheduleDAGInstrs *DAG) override;
};

class FPReload : public ScheduleDAGMutation {
  void apply(ScheduleDAGInstrs *DAG) override;
};
} // namespace

static bool isSubWordStore(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case PARISC::STB:
  case PARISC::STH:
  case PARISC::STB64:
  case PARISC::STH64:
    return MI.hasOneMemOperand() && !MI.hasOrderedMemoryRef() &&
           MI.getOperand(1).isReg() && MI.getOperand(2).isImm();
  default:
    return false;
  }
}

/// Have the values of \p Stores all been computed before the first of them?
static bool valuesReadyFirst(ArrayRef<Store> Stores) {
  unsigned First = Stores.front().SU->NodeNum, LastValue = 0;
  for (const Store &S : Stores) {
    First = std::min(First, S.SU->NodeNum);
    for (const SDep &Pred : S.SU->Preds)
      if (Pred.getKind() == SDep::Data && !Pred.getSUnit()->isBoundaryNode())
        LastValue = std::max(LastValue, Pred.getSUnit()->NodeNum);
  }
  return LastValue < First;
}

/// The load whose value \p Store stores.
static SUnit *getValueLoad(const SUnit &Store) {
  Register Value = Store.getInstr()->getOperand(0).getReg();
  for (const SDep &Pred : Store.Preds) {
    SUnit *Load = Pred.getSUnit();
    if (Pred.getKind() != SDep::Data || Pred.getReg() != Value ||
        Load->isBoundaryNode() || !Load->getInstr()->mayLoad() ||
        Load->getInstr()->hasOrderedMemoryRef())
      continue;
    return Load;
  }
  return nullptr;
}

void StoreOrder::apply(ScheduleDAGInstrs *DAG) {
  SmallDenseMap<Register, SmallVector<Store, 16>, 4> ByBase;
  for (SUnit &SU : DAG->SUnits)
    if (isSubWordStore(*SU.getInstr()))
      ByBase[SU.getInstr()->getOperand(1).getReg()].push_back(
          {&SU, SU.getInstr()->getOperand(2).getImm()});

  auto *MI = static_cast<ScheduleDAGMI *>(DAG);
  for (auto &[Base, Stores] : ByBase) {
    if (Stores.size() < 3)
      continue;
    unsigned Shift = valuesReadyFirst(Stores) ? 4 : 3;
    auto Key = [Shift](const Store &S) {
      return std::make_tuple(
          S.Offset >> Shift, S.Offset & 3,
          reverseBits(uint32_t(S.Offset >> 2) & ((1u << (Shift - 2)) - 1)));
    };
    llvm::stable_sort(Stores, [&](const Store &A, const Store &B) {
      return Key(A) < Key(B);
    });
    for (unsigned I = 1; I < Stores.size(); ++I)
      MI->addEdge(Stores[I].SU, SDep(Stores[I - 1].SU, SDep::Artificial));

    // A copy's loads, scheduled bottom up, would come out in the reverse of
    // the stores' order, and the first store would wait for the last load.
    if (!LoadOrder)
      continue;
    SUnit *Prev = nullptr;
    SmallPtrSet<SUnit *, 16> Seen;
    for (const Store &S : Stores) {
      SUnit *Load = getValueLoad(*S.SU);
      if (!Load || !Seen.insert(Load).second)
        continue;
      if (Prev)
        MI->addEdge(Load, SDep(Prev, SDep::Artificial));
      Prev = Load;
    }
  }
}

void FPReload::apply(ScheduleDAGInstrs *DAG) {
  auto *MI = static_cast<ScheduleDAGMI *>(DAG);
  const TargetInstrInfo *TII = DAG->TII;
  for (SUnit &Load : DAG->SUnits) {
    int LoadFI;
    if (!TII->isLoadFromStackSlot(*Load.getInstr(), LoadFI))
      continue;
    Register Dst = Load.getInstr()->getOperand(0).getReg();
    if (!Dst.isVirtual() ||
        DAG->MRI.getRegClass(Dst) == &PARISC::GPRCRegClass)
      continue;
    SmallVector<SUnit *, 2> Stores;
    for (const SDep &Pred : Load.Preds) {
      int StoreFI;
      SUnit *St = Pred.getSUnit();
      if (Pred.getKind() != SDep::Order || St->isBoundaryNode() ||
          !TII->isStoreToStackSlot(*St->getInstr(), StoreFI) ||
          StoreFI != LoadFI)
        continue;
      Register Src = St->getInstr()->getOperand(0).getReg();
      if (Src.isVirtual() &&
          DAG->MRI.getRegClass(Src) == &PARISC::GPRCRegClass)
        Stores.push_back(St);
    }
    // Run the store ahead of the work just before it.
    for (SUnit *St : Stores) {
      unsigned Moved = 0;
      for (unsigned N = St->NodeNum; N > 0 && Moved < FPReloadDistance; --N) {
        SUnit &Other = DAG->SUnits[N - 1];
        const MachineInstr &OtherMI = *Other.getInstr();
        if (OtherMI.isCopy() || OtherMI.mayStore())
          continue;
        if (MI->addEdge(&Other, SDep(St, SDep::Artificial)))
          ++Moved;
      }
    }
  }
}

std::unique_ptr<ScheduleDAGMutation> llvm::createPARISCStoreOrderMutation() {
  return std::make_unique<StoreOrder>();
}

std::unique_ptr<ScheduleDAGMutation> llvm::createPARISCFPReloadMutation() {
  return std::make_unique<FPReload>();
}
