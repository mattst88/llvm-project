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
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineScheduler.h"
#include "llvm/CodeGen/ScheduleDAGMutation.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

namespace {
struct Store {
  SUnit *SU;
  int64_t Offset;
};

class StoreOrder : public ScheduleDAGMutation {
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
  }
}

std::unique_ptr<ScheduleDAGMutation> llvm::createPARISCStoreOrderMutation() {
  return std::make_unique<StoreOrder>();
}
