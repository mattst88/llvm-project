//===-- PARISCMulBatch.cpp - Run word multiplies side by side -------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A word multiply goes through memory: the operands are stored, loaded into FP
// registers, multiplied by xmpyu, and the product stored and loaded back.  On
// the PA-8x00 a load of a word just stored waits for that store to retire, so
// a run of these one after the other costs 23.6 cycles each.  Done side by
// side, all the stores, then all the FP loads, the xmpyus, the FP stores and
// the loads, they wait together: 12.6 cycles each in pairs, 8.4 in fours and
// 5.6 in twelves.  Group the multiplies of a region that do not depend on each
// other and order the steps across each group.  Each multiply then needs a slot
// of its own while its group runs (see collapseTransferSlots).
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineScheduler.h"
#include "llvm/CodeGen/ScheduleDAGMutation.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

static cl::opt<unsigned>
    MulBatchLimit("parisc-mul-batch-limit", cl::Hidden, cl::init(8),
                  cl::desc("Most word multiplies to run side by side"));

namespace {
class MulBatchMutation : public ScheduleDAGMutation {
  void apply(ScheduleDAGInstrs *DAG) override;
};

// One multiply's instructions, by step.
struct Multiply {
  enum { Store, Load, Mul, ProdStore, ProdLoad, NumSteps };
  SmallVector<SUnit *, 2> Steps[NumSteps];
};
} // namespace

// The stack slot \p MI loads or stores, or -1.
static int slotOf(const MachineInstr &MI) {
  return MI.getNumOperands() > 1 && MI.getOperand(1).isFI()
             ? MI.getOperand(1).getIndex()
             : -1;
}

static Multiply collect(SUnit &X) {
  Multiply M;
  M.Steps[Multiply::Mul].push_back(&X);
  for (const SDep &P : X.Preds) {
    SUnit *L = P.getSUnit();
    if (P.getKind() != SDep::Data || L->isBoundaryNode() ||
        !L->getInstr()->mayLoad())
      continue;
    M.Steps[Multiply::Load].push_back(L);
    for (const SDep &Q : L->Preds)
      if (!Q.isArtificial() && !Q.getSUnit()->isBoundaryNode() &&
          Q.getKind() != SDep::Data && Q.getSUnit()->getInstr()->mayStore() &&
          slotOf(*Q.getSUnit()->getInstr()) != -1 &&
          slotOf(*Q.getSUnit()->getInstr()) == slotOf(*L->getInstr()))
        M.Steps[Multiply::Store].push_back(Q.getSUnit());
  }
  for (const SDep &S : X.Succs) {
    SUnit *F = S.getSUnit();
    if (S.getKind() != SDep::Data || F->isBoundaryNode() ||
        !F->getInstr()->mayStore())
      continue;
    M.Steps[Multiply::ProdStore].push_back(F);
    for (const SDep &T : F->Succs)
      if (!T.isArtificial() && !T.getSUnit()->isBoundaryNode() &&
          T.getKind() != SDep::Data && T.getSUnit()->getInstr()->mayLoad() &&
          slotOf(*T.getSUnit()->getInstr()) != -1 &&
          slotOf(*T.getSUnit()->getInstr()) == slotOf(*F->getInstr()))
        M.Steps[Multiply::ProdLoad].push_back(T.getSUnit());
  }
  return M;
}

// Whether every step of \p A can come before the next step of \p B, and the
// other way round.
static bool canOrder(ScheduleDAGMI &DAG, const Multiply &A, const Multiply &B) {
  for (unsigned I = 0; I + 1 != Multiply::NumSteps; ++I)
    for (SUnit *From : A.Steps[I])
      for (SUnit *To : B.Steps[I + 1])
        if (!DAG.canAddEdge(To, From))
          return false;
  return true;
}

static void order(ScheduleDAGMI &DAG, const Multiply &A, const Multiply &B) {
  for (unsigned I = 0; I + 1 != Multiply::NumSteps; ++I)
    for (SUnit *From : A.Steps[I])
      for (SUnit *To : B.Steps[I + 1])
        if (From != To)
          DAG.addEdge(To, SDep(From, SDep::Artificial));
}

// Whether \p SU loads into an FP register a word stored in this region.
static bool isTransferLoad(const SUnit &SU) {
  unsigned Opc = SU.getInstr()->getOpcode();
  if ((Opc != PARISC::FLDW && Opc != PARISC::FLDWS) ||
      slotOf(*SU.getInstr()) == -1)
    return false;
  return any_of(SU.Preds, [&](const SDep &P) {
    const SUnit *S = P.getSUnit();
    return !P.isArtificial() && P.getKind() != SDep::Data &&
           !S->isBoundaryNode() && S->getInstr()->mayStore() &&
           slotOf(*S->getInstr()) == slotOf(*SU.getInstr());
  });
}

// Such a load waits for its store to retire, and retirement is in order, so
// behind a divide it waits for the divide as well.  Move word to FP registers
// first.  Eight conversions feeding eight divides lost 10% on a PA-8900 when
// each transfer sat between two divides.
static void orderTransfersBeforeDivides(ScheduleDAGMI &DAG) {
  SmallVector<SUnit *, 4> Divides, Loads;
  for (SUnit &SU : DAG.SUnits) {
    switch (SU.getInstr()->getOpcode()) {
    case PARISC::FDIV_SGL:
    case PARISC::FDIV_DBL:
    case PARISC::FSQRT_SGL:
    case PARISC::FSQRT_DBL:
    case PARISC::FDIV_SGL_E:
    case PARISC::FDIV_DBL_E:
    case PARISC::FSQRT_SGL_E:
    case PARISC::FSQRT_DBL_E:
      Divides.push_back(&SU);
      break;
    default:
      if (isTransferLoad(SU))
        Loads.push_back(&SU);
    }
  }
  for (SUnit *D : Divides)
    for (SUnit *L : Loads)
      if (DAG.canAddEdge(D, L))
        DAG.addEdge(D, SDep(L, SDep::Artificial));
}

void MulBatchMutation::apply(ScheduleDAGInstrs *DAG) {
  if (MulBatchLimit < 2)
    return;
  auto &MI = *static_cast<ScheduleDAGMI *>(DAG);
  SmallVector<Multiply, 8> Group;
  auto Flush = [&] {
    // A multiply with itself too: both of its operands are stored before
    // either is loaded.
    for (const Multiply &A : Group)
      for (const Multiply &B : Group)
        order(MI, A, B);
    Group.clear();
  };
  for (SUnit &SU : DAG->SUnits) {
    if (SU.getInstr()->getOpcode() != PARISC::XMPYU)
      continue;
    Multiply M = collect(SU);
    bool Fits = Group.size() < MulBatchLimit;
    for (const Multiply &G : Group)
      Fits = Fits && canOrder(MI, G, M) && canOrder(MI, M, G);
    if (!Fits)
      Flush();
    Group.push_back(std::move(M));
  }
  Flush();
  orderTransfersBeforeDivides(MI);
}

std::unique_ptr<ScheduleDAGMutation> llvm::createPARISCMulBatchMutation() {
  return std::make_unique<MulBatchMutation>();
}
