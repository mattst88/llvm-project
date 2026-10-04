//===-- PARISCISelDAGToDAG.cpp - PARISC DAG->DAG Instruction Selector -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/CodeGen/SelectionDAGISel.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-isel"

namespace {
class PARISCDAGToDAGISel : public SelectionDAGISel {
  // Set per function; referenced by TableGen pattern predicates (e.g. IsWide).
  const PARISCSubtarget *Subtarget = nullptr;

public:
  PARISCDAGToDAGISel(PARISCTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  bool runOnMachineFunction(MachineFunction &MF) override {
    Subtarget = &MF.getSubtarget<PARISCSubtarget>();
    return SelectionDAGISel::runOnMachineFunction(MF);
  }

  void Select(SDNode *Node) override;

#include "PARISCGenDAGISel.inc"
};

class PARISCDAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;

  PARISCDAGToDAGISelLegacy(PARISCTargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISelLegacy(
            ID, std::make_unique<PARISCDAGToDAGISel>(TM, OptLevel)) {}

  StringRef getPassName() const override {
    return "PARISC DAG->DAG Pattern Instruction Selection";
  }
};
} // end anonymous namespace

char PARISCDAGToDAGISelLegacy::ID = 0;

void PARISCDAGToDAGISel::Select(SDNode *Node) {
  if (Node->isMachineOpcode()) {
    Node->setNodeId(-1);
    return;
  }
  SelectCode(Node);
}

FunctionPass *llvm::createPARISCISelDag(PARISCTargetMachine &TM,
                                        CodeGenOptLevel OptLevel) {
  return new PARISCDAGToDAGISelLegacy(TM, OptLevel);
}
