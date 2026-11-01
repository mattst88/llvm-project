//===-- PARISCRedundantExtract.cpp - Remove repeated zero extensions ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// ldb and ldh zero-extend, but an i8 or i16 value that crosses a block is
// promoted to i32 with unknown high bits, so the block that uses it masks it
// again. Walk an extract's source through phis and copies, and drop the extract
// if every definition behind it is already that narrow.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/InitializePasses.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-redundant-extract"

STATISTIC(NumRemoved, "Number of redundant zero extensions removed");

namespace {
class PARISCRedundantExtract : public MachineFunctionPass {
public:
  static char ID;
  PARISCRedundantExtract() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override {
    return "PA-RISC redundant zero extension removal";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

private:
  MachineRegisterInfo *MRI = nullptr;

  bool fitsIn(Register Reg, unsigned Bits, SmallSet<Register, 8> &Seen,
              unsigned Depth) const;
};
} // end anonymous namespace

char PARISCRedundantExtract::ID = 0;

INITIALIZE_PASS(PARISCRedundantExtract, DEBUG_TYPE,
                "PA-RISC redundant zero extension removal", false, false)

FunctionPass *llvm::createPARISCRedundantExtractPass() {
  return new PARISCRedundantExtract();
}

// A register already on the walk is assumed narrow: a cycle through phis adds
// no bits of its own, so the entries around it decide.
bool PARISCRedundantExtract::fitsIn(Register Reg, unsigned Bits,
                                    SmallSet<Register, 8> &Seen,
                                    unsigned Depth) const {
  if (!Reg.isVirtual() || Depth > 8)
    return false;
  if (!Seen.insert(Reg).second)
    return true;
  const MachineInstr *Def = MRI->getVRegDef(Reg);
  if (!Def)
    return false;
  switch (Def->getOpcode()) {
  case PARISC::LDB:
  case PARISC::LDBX:
    return Bits >= 8;
  case PARISC::LDH:
  case PARISC::LDHX:
  case PARISC::LDHX_S:
    return Bits >= 16;
  case PARISC::EXTRU:
    return Def->getOperand(2).getImm() == 31 &&
           Def->getOperand(3).getImm() <= Bits;
  case PARISC::COPY:
    return fitsIn(Def->getOperand(1).getReg(), Bits, Seen, Depth + 1);
  case PARISC::PHI:
    for (unsigned I = 1, E = Def->getNumOperands(); I < E; I += 2)
      if (!fitsIn(Def->getOperand(I).getReg(), Bits, Seen, Depth + 1))
        return false;
    return true;
  default:
    return false;
  }
}

bool PARISCRedundantExtract::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  MRI = &MF.getRegInfo();
  assert(MRI->isSSA() && "runs before phi elimination");

  bool Changed = false;
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : llvm::make_early_inc_range(MBB)) {
      if (MI.getOpcode() != PARISC::EXTRU || MI.getOperand(2).getImm() != 31)
        continue;
      Register Dst = MI.getOperand(0).getReg();
      Register Src = MI.getOperand(1).getReg();
      unsigned Bits = MI.getOperand(3).getImm();
      SmallSet<Register, 8> Seen;
      if (!Dst.isVirtual() || !fitsIn(Src, Bits, Seen, 0) ||
          !MRI->constrainRegClass(Src, MRI->getRegClass(Dst)))
        continue;
      MRI->replaceRegWith(Dst, Src);
      MRI->clearKillFlags(Src);
      MI.eraseFromParent();
      ++NumRemoved;
      Changed = true;
    }
  return Changed;
}
