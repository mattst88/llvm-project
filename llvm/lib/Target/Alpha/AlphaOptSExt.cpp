//===-- AlphaOptSExt.cpp - Remove redundant 32-bit sign extensions --------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A 32-bit value lives in a 64-bit register, and sign_extend_inreg from i32 is
// selected as `addl $x, $31, $y`.  The longword operations (addl, subl, mull,
// s4addl, ...) and ldl already leave their results sign-extended, but the DAG
// is built a block at a time, so it cannot see that a value coming from
// another block, or round a loop, was produced by one of them; the extension
// is then repeated in every block that compares or indexes with the value.
//
// Remove an `addl $x, $31, $y` when $x is already sign-extended from 32 bits,
// following copies, PHIs and the bitwise operations that preserve the
// property back to the operations above or to a signext argument; or when every
// user of $y reads only its low 32 bits, so the upper half it fixes is never
// looked at. This is what RISCVOptWInstrs does for sext.w.
//
// A quadword add, subtract or multiply on the way to $x does not stop the
// first test when every user of its result reads only the low 32 bits: it is
// rewritten as the longword operation, which then sign-extends.  The DAG
// promotes i32 arithmetic to i64 and then extends a value once for each
// compare or return that needs it, so this often leaves an identical longword
// operation beside the rewritten one; the two are merged.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "AlphaMachineFunctionInfo.h"
#include "AlphaSubtarget.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/Support/MathExtras.h"
#include <optional>

using namespace llvm;

#define DEBUG_TYPE "alpha-opt-sext"
#define ALPHA_OPT_SEXT_NAME "Alpha remove redundant sign extensions"

STATISTIC(NumRemovedSExt, "Number of redundant addl $x, $31 removed");
STATISTIC(NumToLongword, "Number of quadword operations made longword");

namespace {
class AlphaOptSExt : public MachineFunctionPass {
public:
  static char ID;
  AlphaOptSExt() : MachineFunctionPass(ID) {}

  bool runOnMachineFunction(MachineFunction &MF) override;

  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    MachineFunctionPass::getAnalysisUsage(AU);
  }

  StringRef getPassName() const override { return ALPHA_OPT_SEXT_NAME; }

private:
  MachineRegisterInfo *MRI = nullptr;
  const TargetInstrInfo *TII = nullptr;
  const AlphaMachineFunctionInfo *AFI = nullptr;

  bool isSignExtended(Register Reg,
                      SmallVectorImpl<MachineInstr *> &Fixable) const;
  bool hasAllLow32Users(Register Reg) const;
  void makeLongword(MachineInstr &MI, SmallVectorImpl<MachineInstr *> &Dead);
  bool mergeWithLongword(MachineInstr &MI,
                         SmallVectorImpl<MachineInstr *> &Dead);
  void mergeIdentical(MachineInstr &MI, SmallVectorImpl<MachineInstr *> &Dead);
};
} // end anonymous namespace

char AlphaOptSExt::ID = 0;

INITIALIZE_PASS(AlphaOptSExt, DEBUG_TYPE, ALPHA_OPT_SEXT_NAME, false, false)

FunctionPass *llvm::createAlphaOptSExt() { return new AlphaOptSExt(); }

static bool isSExtInReg32(const MachineInstr &MI) {
  return MI.getOpcode() == Alpha::ADDL && MI.getOperand(1).isReg() &&
         MI.getOperand(2).isReg() && MI.getOperand(2).getReg() == Alpha::R31;
}

// The longword form of a quadword operation, or 0.
static unsigned getLongwordOpcode(unsigned Opc) {
  switch (Opc) {
  case Alpha::ADDQ:
    return Alpha::ADDL;
  case Alpha::ADDQi:
    return Alpha::ADDLi;
  case Alpha::SUBQ:
    return Alpha::SUBL;
  case Alpha::SUBQi:
    return Alpha::SUBLi;
  case Alpha::MULQ:
    return Alpha::MULL;
  case Alpha::MULQi:
    return Alpha::MULLi;
  case Alpha::S4ADDQ:
    return Alpha::S4ADDL;
  case Alpha::S8ADDQ:
    return Alpha::S8ADDL;
  case Alpha::S4SUBQ:
    return Alpha::S4SUBL;
  case Alpha::S8SUBQ:
    return Alpha::S8SUBL;
  case Alpha::S4ADDQi:
    return Alpha::S4ADDLi;
  case Alpha::S8ADDQi:
    return Alpha::S8ADDLi;
  case Alpha::S4SUBQi:
    return Alpha::S4SUBLi;
  case Alpha::S8SUBQi:
    return Alpha::S8SUBLi;
  default:
    return 0;
  }
}

// The number of low bits MI's result can have set, at most 64.
static unsigned getZExtWidth(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case Alpha::LDBU:
  case Alpha::EXTBL:
  case Alpha::EXTBLi:
    return 8;
  case Alpha::LDWU:
  case Alpha::EXTWL:
  case Alpha::EXTWLi:
    return 16;
  case Alpha::ANDi:
    return 8;
  case Alpha::LDIMM: {
    int64_t V = MI.getOperand(1).getImm();
    return V < 0 ? 64 : 64 - llvm::countl_zero(static_cast<uint64_t>(V));
  }
  case Alpha::ZAPNOTi: {
    // The literal is a byte mask: keeping the low N bytes.
    int64_t M = MI.getOperand(2).getImm();
    if (isMask_64(M))
      return 8 * llvm::popcount(static_cast<uint64_t>(M));
    return 64;
  }
  default:
    return 64;
  }
}

// Whether Reg, a virtual register, holds a 64-bit value that is the sign
// extension of its low 32 bits, once the quadword operations collected in
// Fixable are made longword.
bool AlphaOptSExt::isSignExtended(
    Register Reg, SmallVectorImpl<MachineInstr *> &Fixable) const {
  SmallVector<Register, 8> Worklist{Reg};
  SmallSet<Register, 8> Visited;

  // Queue a register operand whose value must also be sign-extended.  $31 is
  // zero, which is.
  auto Push = [&](const MachineOperand &MO) {
    if (!MO.isReg())
      return false;
    Register R = MO.getReg();
    if (R == Alpha::R31)
      return true;
    if (!R.isVirtual())
      return false;
    Worklist.push_back(R);
    return true;
  };

  while (!Worklist.empty()) {
    Register R = Worklist.pop_back_val();
    if (!Visited.insert(R).second)
      continue;
    MachineInstr *MI = MRI->getVRegDef(R);
    if (!MI)
      return false;

    switch (MI->getOpcode()) {
    // The longword operations sign-extend their 32-bit result.
    case Alpha::ADDL:
    case Alpha::ADDLi:
    case Alpha::SUBL:
    case Alpha::SUBLi:
    case Alpha::MULL:
    case Alpha::MULLi:
    case Alpha::ADDLV:
    case Alpha::ADDLVi:
    case Alpha::SUBLV:
    case Alpha::MULLV:
    case Alpha::MULLVi:
    case Alpha::S4ADDL:
    case Alpha::S8ADDL:
    case Alpha::S4SUBL:
    case Alpha::S8SUBL:
    case Alpha::S4ADDLi:
    case Alpha::S8ADDLi:
    case Alpha::S4SUBLi:
    case Alpha::S8SUBLi:
    case Alpha::LDL:
    case Alpha::LDLg:
    case Alpha::LDLd:
    case Alpha::LDLt:
    case Alpha::LDL_L:
    // These produce values that fit in 31 bits.
    case Alpha::CMPEQ:
    case Alpha::CMPLT:
    case Alpha::CMPLE:
    case Alpha::CMPULT:
    case Alpha::CMPULE:
    case Alpha::CMPEQi:
    case Alpha::CMPLTi:
    case Alpha::CMPLEi:
    case Alpha::CMPULTi:
    case Alpha::CMPULEi:
    case Alpha::CMPBGE:
    case Alpha::LDBU:
    case Alpha::LDWU:
    case Alpha::EXTBL:
    case Alpha::EXTWL:
    case Alpha::EXTBLi:
    case Alpha::EXTWLi:
    case Alpha::ANDi:
    case Alpha::CTPOP:
    case Alpha::CTLZ:
    case Alpha::CTTZ:
    // These sign-extend a narrower value.
    case Alpha::SEXTB:
    case Alpha::SEXTW:
      continue;

    // zapnot keeping at most the low three bytes zero-extends a value of at
    // most 24 bits.
    case Alpha::ZAPNOTi:
      if (MI->getOperand(2).isImm() && (MI->getOperand(2).getImm() & ~7) == 0)
        continue;
      return false;

    // A right shift by at least 33 leaves at most 31 significant bits, and so
    // does a shift of a zero-extended narrower value by enough, like the
    // operand an interpreter takes from the high byte of a 16-bit word.  An
    // arithmetic shift by at least 32 sign-extends what is left.
    case Alpha::SRLi: {
      if (!MI->getOperand(2).isImm())
        return false;
      int64_t Shift = MI->getOperand(2).getImm();
      const MachineOperand &Src = MI->getOperand(1);
      if (Shift >= 33 ||
          (Src.isReg() && Src.getReg().isVirtual() &&
           MRI->getVRegDef(Src.getReg()) &&
           getZExtWidth(*MRI->getVRegDef(Src.getReg())) <= 31 + Shift))
        continue;
      return false;
    }
    case Alpha::SRAi:
      if (MI->getOperand(2).isImm() && MI->getOperand(2).getImm() >= 32)
        continue;
      return false;

    // A constant: lda of a 16-bit displacement from $31, or ldah, which
    // shifts it into bits 16-31 and sign-extends from there.
    case Alpha::LDA:
    case Alpha::LDAH:
      if (MI->getOperand(1).isImm() && MI->getOperand(2).isReg() &&
          MI->getOperand(2).getReg() == Alpha::R31)
        continue;
      return false;

    // A constant of two or three instructions.
    case Alpha::LDIMM:
      if (isInt<32>(MI->getOperand(1).getImm()))
        continue;
      return false;

    // Bitwise operations, and a choice between two values, of sign-extended
    // values are sign-extended.
    case Alpha::AND:
    case Alpha::BIS:
    case Alpha::XOR:
    case Alpha::BIC:
    case Alpha::ORNOT:
    case Alpha::EQV:
      if (Push(MI->getOperand(1)) && Push(MI->getOperand(2)))
        continue;
      return false;
    // The literal, zero-extended from 8 bits, is sign-extended too, and so is
    // its complement.
    case Alpha::BISi:
    case Alpha::XORi:
    case Alpha::BICi:
    case Alpha::ORNOTi:
    case Alpha::EQVi:
      if (Push(MI->getOperand(1)))
        continue;
      return false;
    case Alpha::CMOVNE:
    case Alpha::CMOVEQ:
    case Alpha::CMOVLT:
    case Alpha::CMOVGT:
    case Alpha::CMOVGE:
    case Alpha::CMOVLE:
    case Alpha::CMOVLBS:
    case Alpha::CMOVLBC:
      if (Push(MI->getOperand(1)) && Push(MI->getOperand(3)))
        continue;
      return false;
    // The literal is at most 255.
    case Alpha::CMOVNEi:
    case Alpha::CMOVEQi:
    case Alpha::CMOVLTi:
    case Alpha::CMOVGTi:
    case Alpha::CMOVGEi:
    case Alpha::CMOVLEi:
    case Alpha::CMOVLBSi:
    case Alpha::CMOVLBCi:
      if (Push(MI->getOperand(1)))
        continue;
      return false;

    case Alpha::COPY:
      if (Push(MI->getOperand(1)))
        continue;
      // A signext argument copied out of the register it came in.
      if (AFI->isSExt32Register(R))
        continue;
      return false;
    case Alpha::PHI:
      for (unsigned I = 1, E = MI->getNumOperands(); I != E; I += 2)
        if (!Push(MI->getOperand(I)))
          return false;
      continue;

    default:
      if (getLongwordOpcode(MI->getOpcode())) {
        Fixable.push_back(MI);
        continue;
      }
      return false;
    }
  }

  for (MachineInstr *MI : Fixable)
    if (!hasAllLow32Users(MI->getOperand(0).getReg()))
      return false;
  return true;
}

// Whether operand OpNo of MI is the value a conditional move tests.
static bool isCMOVTest(const MachineInstr &MI, unsigned OpNo) {
  switch (MI.getOpcode()) {
  case Alpha::CMOVNE:
  case Alpha::CMOVEQ:
  case Alpha::CMOVLT:
  case Alpha::CMOVGT:
  case Alpha::CMOVGE:
  case Alpha::CMOVLE:
  case Alpha::CMOVLBS:
  case Alpha::CMOVLBC:
  case Alpha::CMOVNEi:
  case Alpha::CMOVEQi:
  case Alpha::CMOVLTi:
  case Alpha::CMOVGTi:
  case Alpha::CMOVGEi:
  case Alpha::CMOVLEi:
  case Alpha::CMOVLBSi:
  case Alpha::CMOVLBCi:
    return OpNo == 2;
  default:
    return false;
  }
}

// Whether every use of Reg, a virtual register, reads only its low 32 bits.
bool AlphaOptSExt::hasAllLow32Users(Register Reg) const {
  SmallVector<Register, 8> Worklist{Reg};
  SmallSet<Register, 8> Visited;

  while (!Worklist.empty()) {
    Register R = Worklist.pop_back_val();
    if (!Visited.insert(R).second)
      continue;
    for (const MachineOperand &MO : MRI->use_nodbg_operands(R)) {
      const MachineInstr &UseMI = *MO.getParent();
      unsigned OpNo = UseMI.getOperandNo(&MO);
      switch (UseMI.getOpcode()) {
      // The longword operations look only at the low 32 bits of their
      // operands.
      case Alpha::ADDL:
      case Alpha::ADDLi:
      case Alpha::SUBL:
      case Alpha::SUBLi:
      case Alpha::MULL:
      case Alpha::MULLi:
      case Alpha::S4ADDL:
      case Alpha::S8ADDL:
      case Alpha::S4SUBL:
      case Alpha::S8SUBL:
      case Alpha::S4ADDLi:
      case Alpha::S8ADDLi:
      case Alpha::S4SUBLi:
      case Alpha::S8SUBLi:
      // So do the narrow sign extensions.
      case Alpha::SEXTB:
      case Alpha::SEXTW:
        continue;

      // A narrow store reads only the low bits of the value it stores, but
      // all of the base address.
      case Alpha::STL:
      case Alpha::STW:
      case Alpha::STB:
        if (OpNo == 0)
          continue;
        return false;

      // So does a mask or extraction confined to the low four bytes, and a
      // branch on the low bit.
      case Alpha::ANDi:
      case Alpha::BLBC:
      case Alpha::BLBS:
        continue;
      case Alpha::ZAPNOTi:
        if (UseMI.getOperand(2).isImm() &&
            (UseMI.getOperand(2).getImm() & ~0xf) == 0)
          continue;
        return false;
      case Alpha::EXTBLi:
        if (OpNo == 1 && UseMI.getOperand(2).isImm() &&
            UseMI.getOperand(2).getImm() <= 3)
          continue;
        return false;
      case Alpha::EXTWLi:
        if (OpNo == 1 && UseMI.getOperand(2).isImm() &&
            UseMI.getOperand(2).getImm() <= 2)
          continue;
        return false;
      // A left shift by 32 or more discards the upper half; a shorter one
      // moves only low bits into the low half, so it is enough that its
      // users read only that.
      case Alpha::SLLi:
        if (OpNo != 1 || !UseMI.getOperand(2).isImm() ||
            !UseMI.getOperand(0).getReg().isVirtual())
          return false;
        if (UseMI.getOperand(2).getImm() >= 32)
          continue;
        Worklist.push_back(UseMI.getOperand(0).getReg());
        continue;

      // An address computation adds to its base like ADDQ.
      case Alpha::LDA:
      case Alpha::LDAH:
        if (OpNo != 2 || !UseMI.getOperand(0).getReg().isVirtual())
          return false;
        Worklist.push_back(UseMI.getOperand(0).getReg());
        continue;

      // The low 32 bits of the result of these depend only on the low 32
      // bits of their operands, so it is enough that their users read only
      // those.
      case Alpha::ADDQ:
      case Alpha::SUBQ:
      case Alpha::MULQ:
      case Alpha::S4ADDQ:
      case Alpha::S8ADDQ:
      case Alpha::S4SUBQ:
      case Alpha::S8SUBQ:
      case Alpha::ADDQi:
      case Alpha::SUBQi:
      case Alpha::MULQi:
      case Alpha::S4ADDQi:
      case Alpha::S8ADDQi:
      case Alpha::S4SUBQi:
      case Alpha::S8SUBQi:
      case Alpha::AND:
      case Alpha::BIS:
      case Alpha::XOR:
      case Alpha::BIC:
      case Alpha::ORNOT:
      case Alpha::EQV:
      case Alpha::BISi:
      case Alpha::XORi:
      case Alpha::BICi:
      case Alpha::ORNOTi:
      case Alpha::EQVi:
      // So does a conditional move, of the values it chooses between but not
      // of the one it tests.
      case Alpha::CMOVNE:
      case Alpha::CMOVEQ:
      case Alpha::CMOVLT:
      case Alpha::CMOVGT:
      case Alpha::CMOVGE:
      case Alpha::CMOVLE:
      case Alpha::CMOVLBS:
      case Alpha::CMOVLBC:
      case Alpha::CMOVNEi:
      case Alpha::CMOVEQi:
      case Alpha::CMOVLTi:
      case Alpha::CMOVGTi:
      case Alpha::CMOVGEi:
      case Alpha::CMOVLEi:
      case Alpha::CMOVLBSi:
      case Alpha::CMOVLBCi:
      // A copy or PHI passes the value on, so its users must be checked too.
      case Alpha::COPY:
      case Alpha::PHI: {
        if (UseMI.getNumExplicitDefs() == 1 && UseMI.getOperand(0).isReg() &&
            UseMI.getOperand(0).getReg().isVirtual() && OpNo != 0 &&
            !isCMOVTest(UseMI, OpNo)) {
          Worklist.push_back(UseMI.getOperand(0).getReg());
          continue;
        }
        return false;
      }

      default:
        return false;
      }
    }
  }
  return true;
}

// Rewrite MI as its longword form, and if the block already computes the same
// longword operation, use whichever of the two comes first.  The other is
// added to Dead.
void AlphaOptSExt::makeLongword(MachineInstr &MI,
                                SmallVectorImpl<MachineInstr *> &Dead) {
  LLVM_DEBUG(dbgs() << "Making longword: " << MI);
  MI.setDesc(TII->get(getLongwordOpcode(MI.getOpcode())));
  ++NumToLongword;
  mergeIdentical(MI, Dead);
}

// An add of a register and a constant: the register and the constant added
// (negative for a subtract), and whether it is the longword form.
namespace {
struct AddImm {
  Register Src;
  int64_t Imm;
  bool Longword;
};
} // namespace

static std::optional<AddImm> getAddImm(const MachineInstr &MI) {
  auto RegImm = [&](unsigned RegOp, unsigned ImmOp, bool Neg,
                    bool L) -> std::optional<AddImm> {
    const MachineOperand &R = MI.getOperand(RegOp), &I = MI.getOperand(ImmOp);
    if (!R.isReg() || !R.getReg().isVirtual() || !I.isImm())
      return std::nullopt;
    return AddImm{R.getReg(), Neg ? -I.getImm() : I.getImm(), L};
  };
  switch (MI.getOpcode()) {
  case Alpha::LDA:
    return RegImm(2, 1, false, false);
  case Alpha::ADDQi:
    return RegImm(1, 2, false, false);
  case Alpha::SUBQi:
    return RegImm(1, 2, true, false);
  case Alpha::ADDLi:
    return RegImm(1, 2, false, true);
  case Alpha::SUBLi:
    return RegImm(1, 2, true, true);
  default:
    return std::nullopt;
  }
}

// The DAG promotes an i32 add to i64 and then sign-extends the sum for each
// compare that tests it, and the extension is selected with the add as one
// addl or subl.  A store of the sum then takes the unextended quadword add,
// so both are computed:
//
//   subl $0, 1, $1
//   lda $0, -1($0)
//   stl $0, 0($16)
//   beq $1, ...
//
// When every user of the quadword add reads only the low 32 bits, it can be
// the longword one, and the two are merged.
bool AlphaOptSExt::mergeWithLongword(MachineInstr &MI,
                                     SmallVectorImpl<MachineInstr *> &Dead) {
  std::optional<AddImm> Q = getAddImm(MI);
  if (!Q || Q->Longword || Q->Imm < -255 || Q->Imm > 255)
    return false;
  Register Dst = MI.getOperand(0).getReg();
  if (!Dst.isVirtual())
    return false;
  bool Found = false;
  for (const MachineInstr &Other : MRI->use_nodbg_instructions(Q->Src)) {
    if (Other.getParent() != MI.getParent() || is_contained(Dead, &Other))
      continue;
    std::optional<AddImm> L = getAddImm(Other);
    if (L && L->Longword && L->Src == Q->Src && L->Imm == Q->Imm) {
      Found = true;
      break;
    }
  }
  if (!Found || !hasAllLow32Users(Dst))
    return false;

  LLVM_DEBUG(dbgs() << "Making longword to merge: " << MI);
  MI.setDesc(TII->get(Q->Imm < 0 ? Alpha::SUBLi : Alpha::ADDLi));
  while (MI.getNumOperands() > 1)
    MI.removeOperand(1);
  MI.addOperand(MachineOperand::CreateReg(Q->Src, /*isDef=*/false));
  MI.addOperand(MachineOperand::CreateImm(Q->Imm < 0 ? -Q->Imm : Q->Imm));
  MRI->clearKillFlags(Q->Src);
  ++NumToLongword;
  mergeIdentical(MI, Dead);
  return true;
}

void AlphaOptSExt::mergeIdentical(MachineInstr &MI,
                                  SmallVectorImpl<MachineInstr *> &Dead) {
  MachineInstr *Keep = nullptr, *Drop = nullptr;
  for (MachineInstr &Other : *MI.getParent()) {
    if (&Other != &MI &&
        (!Other.isIdenticalTo(MI, MachineInstr::IgnoreVRegDefs) ||
         is_contained(Dead, &Other)))
      continue;
    if (!Keep) {
      Keep = &Other;
      continue;
    }
    Drop = &Other;
    break;
  }
  if (!Drop)
    return;
  Register KeepReg = Keep->getOperand(0).getReg();
  Register DropReg = Drop->getOperand(0).getReg();
  if (!KeepReg.isVirtual() || !DropReg.isVirtual())
    return;
  for (MachineOperand &MO :
       llvm::make_early_inc_range(MRI->use_operands(DropReg)))
    MO.setReg(KeepReg);
  MRI->clearKillFlags(KeepReg);
  Dead.push_back(Drop);
}

bool AlphaOptSExt::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;

  MRI = &MF.getRegInfo();
  TII = MF.getSubtarget().getInstrInfo();
  AFI = MF.getInfo<AlphaMachineFunctionInfo>();
  bool Changed = false;
  SmallVector<MachineInstr *, 4> Dead;
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : llvm::make_early_inc_range(MBB)) {
      if (is_contained(Dead, &MI))
        continue;
      if (mergeWithLongword(MI, Dead)) {
        Changed = true;
        continue;
      }
      if (!isSExtInReg32(MI))
        continue;
      Register Dst = MI.getOperand(0).getReg();
      Register Src = MI.getOperand(1).getReg();
      if (!Dst.isVirtual() || !Src.isVirtual())
        continue;
      SmallVector<MachineInstr *, 4> Fixable;
      if (isSignExtended(Src, Fixable)) {
        for (MachineInstr *F : Fixable)
          makeLongword(*F, Dead);
      } else if (!hasAllLow32Users(Dst)) {
        continue;
      }

      // Leave the copy to the coalescer rather than replacing the register:
      // joining the two live ranges unconditionally lengthens one of them
      // across the whole of a large state machine like BZ2_decompress, and
      // the allocator then spills more than the extension cost.
      LLVM_DEBUG(dbgs() << "Removing redundant sign extension: " << MI);
      MI.setDesc(TII->get(TargetOpcode::COPY));
      MI.removeOperand(2);
      ++NumRemovedSExt;
      Changed = true;
    }
  }
  for (MachineInstr *MI : Dead)
    MI->eraseFromParent();
  return Changed;
}
