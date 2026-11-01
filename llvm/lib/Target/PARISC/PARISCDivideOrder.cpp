//===-- PARISCDivideOrder.cpp - Start divides after independent work ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The PA-8x00 retires in order, so a divide or square root holds what follows
// it in the queues until it finishes.  In a loop the next iteration's divide
// can overlap this one only if it reaches the ALU queue in time, so what counts
// is how many instructions follow the divide, not how many precede it.  In
// nbody's 37-instruction loop one nop after the fdiv costs 12% on a PA-8900 and
// one between its fsqrt and fdiv costs nothing; hoisting the 13 instructions
// that don't need the fdiv gains 8.5%.  So put whatever doesn't depend on a
// divide before it, unless the block has more than a pair of them.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/MachineScheduler.h"
#include "llvm/CodeGen/ScheduleDAGMutation.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

static cl::opt<bool> DivideOrder("parisc-divide-order", cl::Hidden,
                                 cl::init(true),
                                 cl::desc("Order work independent of a divide "
                                          "before it"));

namespace {
class DivideOrderMutation : public ScheduleDAGMutation {
  void apply(ScheduleDAGInstrs *DAG) override;
};
} // namespace

static bool isDivide(const MachineInstr &MI) {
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

void DivideOrderMutation::apply(ScheduleDAGInstrs *DAG) {
  if (!DivideOrder)
    return;
  auto *MI = static_cast<ScheduleDAGMI *>(DAG);
  SmallVector<SUnit *, 4> Divides;
  for (SUnit &SU : DAG->SUnits)
    if (isDivide(*SU.getInstr()))
      Divides.push_back(&SU);
  // More than a pair keeps both units busy anyway, and a divide next to its
  // use is what would make PARISCDivPolarity pad every one of them: spectral's
  // eight divides gained 12 nops and lost 3.4%.
  if (Divides.size() > 2)
    return;
  // addEdge refuses whatever depends on the divide.
  for (SUnit *Divide : Divides)
    for (SUnit &SU : DAG->SUnits)
      if (!isDivide(*SU.getInstr()) && !Divide->isPred(&SU))
        MI->addEdge(Divide, SDep(&SU, SDep::Artificial));
}

std::unique_ptr<ScheduleDAGMutation> llvm::createPARISCDivideOrderMutation() {
  return std::make_unique<DivideOrderMutation>();
}
