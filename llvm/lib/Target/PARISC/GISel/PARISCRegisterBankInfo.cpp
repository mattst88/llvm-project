//===-- PARISCRegisterBankInfo.cpp ----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the targeting of the RegisterBankInfo class for PA-RISC.
//
//===----------------------------------------------------------------------===//

#include "PARISCRegisterBankInfo.h"
#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISCRegisterInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"

#define GET_TARGET_REGBANK_IMPL
#include "PARISCGenRegisterBank.inc"

using namespace llvm;

namespace {

enum PartialMappingIdx {
  PMI_GPR32,
  PMI_GPR64,
  PMI_FPR32,
  PMI_FPR64,
  PMI_Min = PMI_GPR32,
};

const RegisterBankInfo::PartialMapping PartMappings[]{
    {0, 32, PARISC::GPRRegBank},
    {0, 64, PARISC::GPRRegBank},
    {0, 32, PARISC::FPRRegBank},
    {0, 64, PARISC::FPRRegBank},
};

enum ValueMappingIdx {
  InvalidIdx = 0,
  GPR32Idx = 1,
  GPR64Idx = 4,
  FPR32Idx = 7,
  FPR64Idx = 10,
};

const RegisterBankInfo::ValueMapping ValueMappings[] = {
    // invalid
    {nullptr, 0},
    // three operands in 32-bit general registers
    {&PartMappings[PMI_GPR32 - PMI_Min], 1},
    {&PartMappings[PMI_GPR32 - PMI_Min], 1},
    {&PartMappings[PMI_GPR32 - PMI_Min], 1},
    // three operands in 64-bit general registers (the wide ABI)
    {&PartMappings[PMI_GPR64 - PMI_Min], 1},
    {&PartMappings[PMI_GPR64 - PMI_Min], 1},
    {&PartMappings[PMI_GPR64 - PMI_Min], 1},
    // three operands in single-precision floating-point registers
    {&PartMappings[PMI_FPR32 - PMI_Min], 1},
    {&PartMappings[PMI_FPR32 - PMI_Min], 1},
    {&PartMappings[PMI_FPR32 - PMI_Min], 1},
    // three operands in double-precision floating-point registers
    {&PartMappings[PMI_FPR64 - PMI_Min], 1},
    {&PartMappings[PMI_FPR64 - PMI_Min], 1},
    {&PartMappings[PMI_FPR64 - PMI_Min], 1},
};

// A debug value can still name a vreg the legalizer narrowed away: one of a
// width no register has, and with no def left.  Only that width is left to
// map, in doubleword pieces; nothing reads them, but the mapping must cover
// it.
const RegisterBankInfo::PartialMapping DebugPieces[]{
    {0, 64, PARISC::GPRRegBank},   {64, 64, PARISC::GPRRegBank},
    {128, 64, PARISC::GPRRegBank}, {192, 64, PARISC::GPRRegBank},
    {256, 64, PARISC::GPRRegBank}, {320, 64, PARISC::GPRRegBank},
    {384, 64, PARISC::GPRRegBank}, {448, 64, PARISC::GPRRegBank},
};

// A type alone does not say whether a value is an integer or a float, so a
// load, a store or a copy is placed in the bank the value it moves belongs to.
bool isFPOpcode(unsigned Opc) {
  switch (Opc) {
  case TargetOpcode::G_FADD:
  case TargetOpcode::G_FSUB:
  case TargetOpcode::G_FMUL:
  case TargetOpcode::G_FDIV:
  case TargetOpcode::G_STRICT_FADD:
  case TargetOpcode::G_STRICT_FSUB:
  case TargetOpcode::G_STRICT_FMUL:
  case TargetOpcode::G_STRICT_FDIV:
  case TargetOpcode::G_FNEG:
  case TargetOpcode::G_FABS:
  case TargetOpcode::G_FSQRT:
  case TargetOpcode::G_FMA:
  case TargetOpcode::G_FCONSTANT:
  case TargetOpcode::G_FPEXT:
  case TargetOpcode::G_FPTRUNC:
  case PARISC::G_PARISC_FCNVXF:
  case PARISC::G_PARISC_FCNVFXT:
  case PARISC::G_PARISC_XMPYU:
    return true;
  default:
    return false;
  }
}

// A load, a store, a phi, a select and a freeze only move a value, and an
// undefined value is not computed at all; its type does not say whether it is
// an integer or a float.
bool movesValue(unsigned Opc) {
  switch (Opc) {
  case TargetOpcode::G_LOAD:
  case TargetOpcode::G_STORE:
  case TargetOpcode::G_PHI:
  case TargetOpcode::G_SELECT:
  case TargetOpcode::G_FREEZE:
  case TargetOpcode::G_IMPLICIT_DEF:
    return true;
  default:
    return false;
  }
}

bool isFPRPhysReg(Register Reg) {
  return Reg.isPhysical() && (PARISC::FPR32RegClass.contains(Reg) ||
                              PARISC::FPR64RegClass.contains(Reg));
}

} // end anonymous namespace

// Whether the instruction defining Reg leaves it in a floating-point register.
bool PARISCGISel::isFPDef(Register Reg, const MachineRegisterInfo &MRI) {
  if (!Reg.isVirtual())
    return isFPRPhysReg(Reg);
  if (const RegisterBank *RB = MRI.getRegBankOrNull(Reg))
    return RB->getID() == PARISC::FPRRegBankID;
  const MachineInstr *Def = MRI.getVRegDef(Reg);
  if (!Def)
    return false;
  if (Def->isCopy())
    return isFPRPhysReg(Def->getOperand(1).getReg());
  // An element of a vector being scalarized comes from wherever the vector
  // does: the matching element of a build, or an operation not split yet.
  if (Def->getOpcode() == TargetOpcode::G_UNMERGE_VALUES) {
    Register Vec = Def->getOperand(Def->getNumDefs()).getReg();
    const MachineInstr *VecDef = MRI.getVRegDef(Vec);
    if (!MRI.getType(Vec).isVector() || !VecDef)
      return false;
    if (VecDef->getOpcode() == TargetOpcode::G_BUILD_VECTOR &&
        VecDef->getNumOperands() == Def->getNumOperands())
      return isFPDef(
          VecDef
              ->getOperand(
                  Def->findRegisterDefOperandIdx(Reg, /*TRI=*/nullptr) + 1)
              .getReg(),
          MRI);
    return isFPOpcode(VecDef->getOpcode());
  }
  if (Def->getOpcode() == TargetOpcode::G_FREEZE)
    return isFPDef(Def->getOperand(1).getReg(), MRI);
  return isFPOpcode(Def->getOpcode());
}

// Whether some instruction using Reg wants it in a floating-point register.
// Visited holds the phis and selects already followed, which can form a cycle.
static bool hasFPUse(Register Reg, const MachineRegisterInfo &MRI,
                     SmallPtrSetImpl<const MachineInstr *> &Visited) {
  for (const MachineInstr &Use : MRI.use_nodbg_instructions(Reg)) {
    // A compare's answer is an integer, but what it compares is not.
    if (isFPOpcode(Use.getOpcode()) || Use.getOpcode() == TargetOpcode::G_FCMP)
      return true;
    if (Use.isCopy() && isFPRPhysReg(Use.getOperand(0).getReg()))
      return true;
    // An element built into a vector being scalarized goes wherever the
    // vector goes: to an operation not split yet, or out of the matching
    // element of its split.
    if (Use.getOpcode() == TargetOpcode::G_BUILD_VECTOR) {
      unsigned Idx = Use.findRegisterUseOperandIdx(Reg, /*TRI=*/nullptr) - 1;
      for (const MachineInstr &VecUse :
           MRI.use_nodbg_instructions(Use.getOperand(0).getReg())) {
        if (isFPOpcode(VecUse.getOpcode()))
          return true;
        if (VecUse.getOpcode() == TargetOpcode::G_UNMERGE_VALUES &&
            VecUse.getNumOperands() == Use.getNumOperands() &&
            hasFPUse(VecUse.getOperand(Idx).getReg(), MRI, Visited))
          return true;
      }
      continue;
    }
    // A select or a phi only moves the value: it goes where the other values
    // moved with it come from or where the result goes.
    unsigned First;
    if (Use.getOpcode() == TargetOpcode::G_SELECT &&
        Use.getOperand(1).getReg() != Reg)
      First = 2;
    else if (Use.getOpcode() == TargetOpcode::G_PHI ||
             Use.getOpcode() == TargetOpcode::G_FREEZE)
      First = 1;
    else
      continue;
    if (!Visited.insert(&Use).second)
      continue;
    unsigned Step = Use.getOpcode() == TargetOpcode::G_PHI ? 2 : 1;
    for (unsigned I = First, E = Use.getNumOperands(); I < E; I += Step) {
      Register Other = Use.getOperand(I).getReg();
      if (Other != Reg && PARISCGISel::isFPDef(Other, MRI))
        return true;
    }
    if (hasFPUse(Use.getOperand(0).getReg(), MRI, Visited))
      return true;
  }
  return false;
}

bool PARISCGISel::hasFPUse(Register Reg, const MachineRegisterInfo &MRI) {
  SmallPtrSet<const MachineInstr *, 8> Visited;
  return ::hasFPUse(Reg, MRI, Visited);
}

namespace {

using PARISCGISel::hasFPUse;
using PARISCGISel::isFPDef;

// Whether the value a load, store, phi, select or freeze moves belongs in the
// floating-point registers: whether what produces it or what consumes it works
// there.  PA-RISC has no move between the two register files, so placing such
// a value in the general registers leaves a copy nothing can carry out.
bool movesFPValue(const MachineInstr &MI, const MachineRegisterInfo &MRI) {
  auto Reg = [&](unsigned I) { return MI.getOperand(I).getReg(); };
  switch (MI.getOpcode()) {
  case TargetOpcode::G_STORE:
    // A floating-point store writes the whole register; the byte or halfword
    // stores the legalizer splits an unaligned float into come from a general
    // register.
    if ((*MI.memoperands_begin())->getSizeInBits() !=
        MRI.getType(Reg(0)).getSizeInBits())
      return false;
    return isFPDef(Reg(0), MRI);
  case TargetOpcode::G_LOAD:
    return hasFPUse(Reg(0), MRI);
  case TargetOpcode::G_SELECT:
    return isFPDef(Reg(2), MRI) || isFPDef(Reg(3), MRI) ||
           hasFPUse(Reg(0), MRI);
  case TargetOpcode::G_PHI:
    for (unsigned I = 1, E = MI.getNumOperands(); I < E; I += 2)
      if (isFPDef(Reg(I), MRI))
        return true;
    return hasFPUse(Reg(0), MRI);
  case TargetOpcode::G_FREEZE:
    return isFPDef(Reg(1), MRI) || hasFPUse(Reg(0), MRI);
  case TargetOpcode::G_IMPLICIT_DEF:
    // An undefined value goes wherever its users want it, including a phi or
    // select that moves a float.  Those only look back at what defines their
    // operands, and this defines nothing they would ask about in turn.
    if (hasFPUse(Reg(0), MRI))
      return true;
    for (const MachineInstr &Use : MRI.use_nodbg_instructions(Reg(0)))
      if ((Use.getOpcode() == TargetOpcode::G_PHI ||
           Use.getOpcode() == TargetOpcode::G_SELECT) &&
          movesFPValue(Use, MRI))
        return true;
    return false;
  default:
    return false;
  }
}

// Whether a narrow doubleword is the one an inline asm operand takes in a
// general register pair: copied into a GR64 register, or out of one.
bool isGRPairValue(Register Reg, const MachineRegisterInfo &MRI) {
  auto IsPair = [&](Register R) {
    return R.isVirtual() && MRI.getRegClassOrNull(R) == &PARISC::GR64RegClass;
  };
  for (const MachineInstr &Use : MRI.use_nodbg_instructions(Reg))
    if (Use.isCopy() && IsPair(Use.getOperand(0).getReg()))
      return true;
  const MachineInstr *Def = MRI.getVRegDef(Reg);
  return Def && Def->isCopy() && IsPair(Def->getOperand(1).getReg());
}

} // end anonymous namespace

PARISCRegisterBankInfo::PARISCRegisterBankInfo(const TargetRegisterInfo &TRI) {}

const RegisterBankInfo::InstructionMapping &
PARISCRegisterBankInfo::getInstrMapping(const MachineInstr &MI) const {
  const MachineFunction &MF = *MI.getParent()->getParent();
  const MachineRegisterInfo &MRI = MF.getRegInfo();
  unsigned Opc = MI.getOpcode();

  // Try the default mapping first: it handles the instructions whose operands
  // already have register classes.
  if (!MI.isPreISelOpcode()) {
    const InstructionMapping &Mapping = getInstrMappingImpl(MI);
    if (Mapping.isValid())
      return Mapping;
  }

  unsigned NumOperands = MI.getNumOperands();
  SmallVector<const ValueMapping *, 4> OpdsMapping(NumOperands);

  // Size and bank come from the first typed operand: every generic instruction
  // handled here has operands of a single type.
  unsigned Size = 32;
  bool IsFP = isFPOpcode(Opc) || Opc == TargetOpcode::G_FCMP;
  for (const MachineOperand &MO : MI.operands()) {
    if (!MO.isReg() || !MO.getReg())
      continue;
    LLT Ty = MRI.getType(MO.getReg());
    if (!Ty.isValid())
      continue;
    Size = Ty.getSizeInBits();
    if (Ty.isPointer())
      IsFP = false;
    else if (movesValue(Opc))
      // Narrow, a doubleword left whole has no general register to go to.
      IsFP = (Size == 64 && !MF.getSubtarget<PARISCSubtarget>().isWide()) ||
             movesFPValue(MI, MRI);
    break;
  }

  unsigned Idx;
  if (IsFP)
    Idx = Size == 64 ? FPR64Idx : FPR32Idx;
  else
    Idx = Size == 64 ? GPR64Idx : GPR32Idx;

  // A copy-like instruction -- a phi, or a plain copy -- carries one mapping
  // for all of its operands rather than one each, and the mapping's operand
  // count is checked against that.  A phi also has basic blocks among its
  // operands, which have no bank at all.
  if (MI.isCopy() || Opc == TargetOpcode::G_PHI || MI.isPHI()) {
    const ValueMapping *Mapping = &ValueMappings[Idx];
    return getInstructionMapping(DefaultMappingID, /*Cost=*/1,
                                 getOperandsMapping({Mapping}),
                                 /*NumOperands=*/1);
  }

  // Otherwise each operand is mapped by its own size: in the wide ABI a
  // pointer is 64 bits wide while the value a load or store moves may be 32,
  // and an extension's source is narrower than its result.  A pointer always
  // lives in a general register.  A merge or unmerge joins the words of a
  // double, which is in a floating-point register while they are not, or
  // those of an inline asm operand's register pair.
  bool Words = Opc == TargetOpcode::G_MERGE_VALUES ||
               Opc == TargetOpcode::G_UNMERGE_VALUES;
  bool Pair =
      Words && isGRPairValue(MI.getOperand(Opc == TargetOpcode::G_MERGE_VALUES
                                               ? 0
                                               : NumOperands - 1)
                                 .getReg(),
                             MRI);
  for (unsigned I = 0; I != NumOperands; ++I) {
    const MachineOperand &MO = MI.getOperand(I);
    if (!MO.isReg() || !MO.getReg())
      continue;
    LLT Ty = MRI.getType(MO.getReg());
    if (!Ty.isValid()) {
      OpdsMapping[I] = &ValueMappings[Idx];
      continue;
    }
    if (MI.isDebugInstr() && Ty.getSizeInBits() > 32 &&
        Ty.getSizeInBits() != 64) {
      unsigned Pieces = divideCeil(Ty.getSizeInBits(), 64);
      if (Pieces > std::size(DebugPieces))
        return getInvalidInstructionMapping();
      OpdsMapping[I] = &getValueMapping(DebugPieces, Pieces);
      continue;
    }
    bool Wide = Ty.getSizeInBits() == 64;
    if (Words) {
      OpdsMapping[I] =
          &ValueMappings[Wide ? (Pair ? GPR64Idx : FPR64Idx) : GPR32Idx];
      continue;
    }
    // A select's condition is an integer whatever it chooses between, and a
    // floating-point compare's answer is an integer too.
    bool IsCond = (Opc == TargetOpcode::G_SELECT && I == 1) ||
                  (Opc == TargetOpcode::G_FCMP && I == 0);
    if (IsFP && !Ty.isPointer() && !IsCond)
      OpdsMapping[I] = &ValueMappings[Wide ? FPR64Idx : FPR32Idx];
    else
      OpdsMapping[I] = &ValueMappings[Wide ? GPR64Idx : GPR32Idx];
  }

  return getInstructionMapping(DefaultMappingID, /*Cost=*/1,
                               getOperandsMapping(OpdsMapping), NumOperands);
}
