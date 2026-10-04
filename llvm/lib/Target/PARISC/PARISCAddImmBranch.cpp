//===-- PARISCAddImmBranch.cpp - Form addib from ldo and a branch ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A counted loop closes with a step of its counter and a compare of the new
// value with zero:
//
//   ldo -1(%r25), %r25
//   ...
//   comb,<> %r25, %r0, .Lloop
//
// addib adds a five-bit immediate to a register and branches on the sum, so
// the two are one instruction, as gcc's decrement_and_branch_until_zero:
//
//   ...
//   addib,<> -1, %r25, .Lloop
//
// The add moves down to the branch, so nothing between may read or write the
// counter.  An equality condition holds of the sum whatever it is; a signed
// one is taken of the sum before it wraps, so it needs an add that does not
// overflow in the width the branch compares.
//
// This runs after branch relaxation, which addib's reach, the same as comb's,
// leaves correct: dropping the ldo only brings branches closer.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/InitializePasses.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-addib"

STATISTIC(NumFormed, "Number of addib formed");

namespace {
class PARISCAddImmBranch : public MachineFunctionPass {
public:
  static char ID;
  PARISCAddImmBranch() : MachineFunctionPass(ID) {}
  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override { return "PA-RISC addib formation"; }
  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setNoVRegs();
  }
};

// The relation a branch tests of its counter and zero.
enum class Rel { EQ, NE, LT, LE, GT, GE, ULE, UGT, None };
} // end anonymous namespace

char PARISCAddImmBranch::ID = 0;
INITIALIZE_PASS(PARISCAddImmBranch, DEBUG_TYPE, "PA-RISC addib formation",
                false, false)

FunctionPass *llvm::createPARISCAddImmBranchPass() {
  return new PARISCAddImmBranch();
}

// The relation of a compare-and-branch's first operand to its second, and
// whether it compares doublewords.
static Rel getRel(unsigned Opc, bool &Double) {
  Double = false;
  switch (Opc) {
  case PARISC::CMPB_D_EQ:
  case PARISC::CMPIB_D_EQ:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_EQ:
  case PARISC::CMPIB_EQ:
    return Rel::EQ;
  case PARISC::CMPB_D_NE:
  case PARISC::CMPIB_D_NE:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_NE:
  case PARISC::CMPIB_NE:
    return Rel::NE;
  case PARISC::CMPB_D_LT:
  case PARISC::CMPIB_D_LT:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_LT:
  case PARISC::CMPIB_LT:
    return Rel::LT;
  case PARISC::CMPB_D_LE:
  case PARISC::CMPIB_D_LE:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_LE:
  case PARISC::CMPIB_LE:
    return Rel::LE;
  case PARISC::CMPB_D_GT:
  case PARISC::CMPIB_D_GT:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_GT:
  case PARISC::CMPIB_GT:
    return Rel::GT;
  case PARISC::CMPB_D_GE:
  case PARISC::CMPIB_D_GE:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_GE:
  case PARISC::CMPIB_GE:
    return Rel::GE;
  case PARISC::CMPB_D_ULE:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_ULE:
  case PARISC::CMPIB_ULE:
    return Rel::ULE;
  case PARISC::CMPB_D_UGT:
    Double = true;
    [[fallthrough]];
  case PARISC::COMB_UGT:
  case PARISC::CMPIB_UGT:
    return Rel::UGT;
  default:
    return Rel::None;
  }
}

static Rel swapRel(Rel R) {
  switch (R) {
  case Rel::LT:
    return Rel::GT;
  case Rel::LE:
    return Rel::GE;
  case Rel::GT:
    return Rel::LT;
  case Rel::GE:
    return Rel::LE;
  case Rel::ULE:
  case Rel::UGT:
    // 0 <=u x and 0 >u x say nothing an add condition can.
    return Rel::None;
  default:
    return R;
  }
}

// cmpib's relation of an immediate to its register, as the register's to
// zero: the SelectionDAG says x >= 0 as -1 < x and x <= 0 as 1 > x.
static Rel swapImmRel(Rel R, int64_t Imm) {
  if (Imm == 0)
    return swapRel(R);
  if (Imm == -1)
    return R == Rel::LT ? Rel::GE : R == Rel::GE ? Rel::LT : Rel::None;
  if (Imm == 1)
    return R == Rel::GT ? Rel::LE : R == Rel::LE ? Rel::GT : Rel::None;
  return Rel::None;
}

// The addib that branches when the sum stands in relation R to zero.
static unsigned getAddImmBranch(Rel R, bool Double) {
  switch (R) {
  case Rel::EQ:
  case Rel::ULE: // x <=u 0 is x == 0
    return Double ? PARISC::ADDIB_D_EQ : PARISC::ADDIB_EQ;
  case Rel::NE:
  case Rel::UGT: // x >u 0 is x != 0
    return Double ? PARISC::ADDIB_D_NE : PARISC::ADDIB_NE;
  case Rel::LT:
    return Double ? PARISC::ADDIB_D_LT : PARISC::ADDIB_LT;
  case Rel::LE:
    return Double ? PARISC::ADDIB_D_LE : PARISC::ADDIB_LE;
  case Rel::GT:
    return Double ? PARISC::ADDIB_D_GT : PARISC::ADDIB_GT;
  case Rel::GE:
    return Double ? PARISC::ADDIB_D_GE : PARISC::ADDIB_GE;
  default:
    return 0;
  }
}

static bool isSigned(Rel R) {
  return R == Rel::LT || R == Rel::LE || R == Rel::GT || R == Rel::GE;
}

bool PARISCAddImmBranch::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();

  bool Changed = false;
  for (MachineBasicBlock &MBB : MF) {
    MachineBasicBlock::iterator Br = MBB.getFirstTerminator();
    if (Br == MBB.end())
      continue;
    bool Double;
    Rel R = getRel(Br->getOpcode(), Double);
    if (R == Rel::None)
      continue;

    // The counter, and the relation it stands in to zero.
    Register Reg;
    const MachineOperand &A = Br->getOperand(0), &B = Br->getOperand(1);
    if (A.isImm()) {
      Reg = B.getReg();
      R = swapImmRel(R, A.getImm());
    } else if (B.getReg() == PARISC::R0) {
      Reg = A.getReg();
    } else if (A.getReg() == PARISC::R0) {
      Reg = B.getReg();
      R = swapRel(R);
    } else {
      continue;
    }
    if (R == Rel::None || Reg == PARISC::R0)
      continue;

    // The step of the counter, with nothing between it and the branch that
    // reads or writes the counter.
    MachineBasicBlock::iterator Step = Br;
    MachineInstr *Ldo = nullptr;
    while (Step != MBB.begin()) {
      --Step;
      if (Step->isDebugInstr())
        continue;
      if (Step->getOpcode() == PARISC::LDO ||
          Step->getOpcode() == PARISC::LDO64) {
        if (Step->getOperand(0).getReg() == Reg &&
            Step->getOperand(1).getReg() == Reg &&
            Step->getOperand(2).isImm() &&
            isInt<5>(Step->getOperand(2).getImm()))
          Ldo = &*Step;
        if (Step->getOperand(0).getReg() == Reg)
          break;
      }
      if (Step->readsRegister(Reg, TRI) || Step->modifiesRegister(Reg, TRI))
        break;
    }
    if (!Ldo || Ldo->isBundled() || Ldo->getPreInstrSymbol() ||
        Ldo->getPostInstrSymbol())
      continue;
    // A signed condition is of the sum before it wraps: the add must not
    // overflow, in the width the branch compares.
    if (isSigned(R) && (!Ldo->getFlag(MachineInstr::NoSWrap) ||
                        Double != (Ldo->getOpcode() == PARISC::LDO64)))
      continue;

    unsigned Opc = getAddImmBranch(R, Double);
    int64_t Imm = Ldo->getOperand(2).getImm();
    bool Dead = Br->killsRegister(Reg, TRI);
    MachineInstr *AddB =
        BuildMI(MBB, Br, Br->getDebugLoc(), TII->get(Opc))
            .addImm(Imm)
            .addReg(Reg)
            .add(Br->getOperand(2))
            .addImm(0)
            .addReg(Reg, RegState::ImplicitDefine | getDeadRegState(Dead));

    // A debug value of the counter between the two now sees it before the
    // step, so describe the stepped value in terms of it.
    for (MachineBasicBlock::iterator I = std::next(Ldo->getIterator());
         I != AddB->getIterator(); ++I) {
      if (!I->isDebugValue() || !I->hasDebugOperandForReg(Reg))
        continue;
      if (I->isDebugValueList() || I->isIndirectDebugValue()) {
        I->setDebugValueUndef();
        continue;
      }
      I->getDebugExpressionOp().setMetadata(DIExpression::prepend(
          I->getDebugExpression(), DIExpression::StackValue, Imm));
    }
    if (unsigned Num = Ldo->peekDebugInstrNum())
      MF.makeDebugValueSubstitution(
          {Num, 0}, {AddB->getDebugInstrNum(), AddB->getNumOperands() - 1});

    Ldo->eraseFromParent();
    Br->eraseFromParent();
    ++NumFormed;
    Changed = true;
  }
  return Changed;
}
