//===-- AlphaRegisterBankInfo.cpp -----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the targeting of the RegisterBankInfo class for Alpha.
//
//===----------------------------------------------------------------------===//

#include "AlphaRegisterBankInfo.h"
#include "AlphaSubtarget.h"
#include "MCTargetDesc/AlphaMCTargetDesc.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/CodeGen/GlobalISel/GenericMachineInstrs.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/Support/MathExtras.h"
#include <array>

#define GET_TARGET_REGBANK_IMPL
#include "AlphaGenRegisterBank.inc"

using namespace llvm;

namespace llvm {
namespace Alpha {

enum PartialMappingIdx {
  PMI_GPR64,
  PMI_FPR64,
  PMI_Min = PMI_GPR64,
};

const RegisterBankInfo::PartialMapping PartMappings[]{
    {0, 64, GPRRegBank},
    {0, 64, FPRRegBank},
};

enum ValueMappingIdx {
  InvalidIdx = 0,
  GPR3OpsIdx = 1,
  FPR3OpsIdx = 4,
};

const RegisterBankInfo::ValueMapping ValueMappings[] = {
    // invalid
    {nullptr, 0},
    // three operands in integer registers
    {&PartMappings[PMI_GPR64 - PMI_Min], 1},
    {&PartMappings[PMI_GPR64 - PMI_Min], 1},
    {&PartMappings[PMI_GPR64 - PMI_Min], 1},
    // three operands in floating-point registers
    {&PartMappings[PMI_FPR64 - PMI_Min], 1},
    {&PartMappings[PMI_FPR64 - PMI_Min], 1},
    {&PartMappings[PMI_FPR64 - PMI_Min], 1},
};

} // end namespace Alpha
} // end namespace llvm

// The legalizer replaces a value that is too wide for the target with the
// pieces it splits into, but a debug instruction that named the original
// register goes on naming it, so that register outlives its definition.  It
// can be wider than any Alpha register -- a <3 x ptr> is 192 bits -- and a
// mapping has to account for every bit of the value it maps, so such a
// register is described as a run of 64-bit pieces.  No code comes of that:
// RegBankSelect inserts nothing for a debug instruction, and a mapping of more
// than one piece is never mistaken for a plain reassignment of the register.
static constexpr unsigned MaxWideDebugParts = 64;

static const RegisterBankInfo::PartialMapping *
getWideDebugBreakDown(bool IsFP) {
  auto Build = [](const RegisterBank &RB) {
    std::array<RegisterBankInfo::PartialMapping, MaxWideDebugParts> Parts;
    for (unsigned I = 0; I != MaxWideDebugParts; ++I)
      Parts[I] = RegisterBankInfo::PartialMapping(I * 64, 64, RB);
    return Parts;
  };
  static const auto GPRParts = Build(Alpha::GPRRegBank);
  static const auto FPRParts = Build(Alpha::FPRRegBank);
  return IsFP ? FPRParts.data() : GPRParts.data();
}

// There is no way to tell an integer from a floating-point value by its type
// alone, so a load or a store is placed in the bank the value it moves comes
// from or goes to.
static bool isFPOpcode(unsigned Opc) {
  switch (Opc) {
  case TargetOpcode::G_FADD:
  case TargetOpcode::G_FSUB:
  case TargetOpcode::G_FMUL:
  case TargetOpcode::G_FDIV:
  case TargetOpcode::G_FNEG:
  case TargetOpcode::G_FABS:
  case TargetOpcode::G_FCONSTANT:
  case TargetOpcode::G_FPEXT:
  case TargetOpcode::G_FPTRUNC:
  case TargetOpcode::G_FSQRT:
  case TargetOpcode::G_FMA:
  case TargetOpcode::G_FREM:
  case TargetOpcode::G_FCOPYSIGN:
  case TargetOpcode::G_FMINNUM:
  case TargetOpcode::G_FMAXNUM:
    return true;
  // G_FCMP, G_SITOFP, G_FPTOSI, G_UITOFP, G_FPTOUI and G_SELECT are absent on
  // purpose.  This asks whether every register an opcode touches is floating,
  // which is what makes it usable for both the value a load defines and the
  // value a store uses.  Those six have one end in each bank -- a compare
  // answers in an integer register, a conversion has an integer on one side --
  // and G_SELECT follows the type of what it chooses between.  getInstrMapping
  // names their operands one at a time instead.
  default:
    return false;
  }
}

static bool isFPRegister(Register Reg, const MachineRegisterInfo &MRI) {
  if (Reg.isPhysical())
    return Alpha::FPRCRegClass.contains(Reg);
  if (const TargetRegisterClass *RC = MRI.getRegClassOrNull(Reg))
    // F4RC and F8RC hold the same registers as FPRC but are not subclasses of
    // it, so asking FPRC alone misses the class an inline asm "f" operand is
    // given.
    return Alpha::FPRCRegClass.hasSubClassEq(RC) ||
           Alpha::F4RCRegClass.hasSubClassEq(RC) ||
           Alpha::F8RCRegClass.hasSubClassEq(RC);
  return false;
}

static bool definedByFP(Register Reg, const MachineRegisterInfo &MRI,
                        SmallPtrSetImpl<const MachineInstr *> *Seen = nullptr) {
  MachineInstr *Def = MRI.getVRegDef(Reg);
  if (!Def)
    return false;
  if (isFPOpcode(Def->getOpcode()))
    return true;
  // An argument arrives as a copy out of the register it was passed in.
  if (Def->isCopy() && Def->getOperand(1).getReg().isPhysical())
    return isFPRegister(Def->getOperand(1).getReg(), MRI);
  // A phi is floating when any value reaching it is, which is the same
  // question getInstrMapping asks of the phi itself.  Without this a value
  // that only ever comes out of a phi looks integer to the store that consumes
  // it, and the two banks then disagree -- the store reads it back through the
  // stack instead of storing the floating register it is already in.  The
  // walk is guarded because a loop's phi reaches itself.
  if (Def->isPHI()) {
    SmallPtrSet<const MachineInstr *, 8> Local;
    if (!Seen)
      Seen = &Local;
    if (!Seen->insert(Def).second)
      return false;
    for (unsigned I = 1, E = Def->getNumOperands(); I < E; I += 2)
      if (Def->getOperand(I).isReg() &&
          definedByFP(Def->getOperand(I).getReg(), MRI, Seen))
        return true;
  }
  return false;
}

static bool usedByFP(Register Reg, const MachineRegisterInfo &MRI) {
  for (const MachineInstr &Use : MRI.use_nodbg_instructions(Reg)) {
    if (isFPOpcode(Use.getOpcode()))
      return true;
    // A returned value is copied into the register it goes back in.
    if (Use.isCopy() && Use.getOperand(0).getReg().isPhysical() &&
        isFPRegister(Use.getOperand(0).getReg(), MRI))
      return true;
  }
  return false;
}

AlphaRegisterBankInfo::AlphaRegisterBankInfo() : AlphaGenRegisterBankInfo() {}

const RegisterBankInfo::InstructionMapping &
AlphaRegisterBankInfo::getInstrMapping(const MachineInstr &MI) const {
  unsigned Opc = MI.getOpcode();

  if (!isPreISelGenericOpcode(Opc)) {
    const InstructionMapping &Mapping = getInstrMappingImpl(MI);
    if (Mapping.isValid())
      return Mapping;
  }

  using namespace TargetOpcode;

  const MachineFunction &MF = *MI.getParent()->getParent();
  const MachineRegisterInfo &MRI = MF.getRegInfo();
  unsigned NumOperands = MI.getNumOperands();

  const ValueMapping *OperandsMapping =
      &Alpha::ValueMappings[Alpha::GPR3OpsIdx];

  // A debug instruction generates no code, but it still names registers, and
  // RegBankSelect asks for a mapping of it like any other.  Leaving these
  // opcodes without one fails the whole function over an instruction that will
  // be dropped, which is what sent every function carrying debug information to
  // the SelectionDAG path.  This asks isDebugInstr rather than naming DBG_VALUE
  // and its relatives one at a time because the answer is the same for all of
  // them, present and future.
  if (MI.isDebugInstr()) {
    SmallVector<const ValueMapping *, 4> Ops(NumOperands, nullptr);
    for (unsigned I = 0; I != NumOperands; ++I) {
      const MachineOperand &MO = MI.getOperand(I);
      // A variable, an expression and a constant location are not registers,
      // and a physical register has no type; verify() wants no mapping for
      // either kind.
      if (!MO.isReg() || !MO.getReg() || MO.getReg().isPhysical())
        continue;
      // A register that already has a bank is reported as being in it, so that
      // the mapping asks for no repair; a debug instruction must not be given
      // one, and RegBankSelect would throw it away in any case.
      //
      // The branch that matters is the other one.  A debug value may come
      // before the instruction that defines the register it names -- a
      // variable is described where it is declared, which is above the
      // arithmetic that computes it -- and a register with no bank yet is one
      // RegBankSelect assigns from this mapping alone.  Naming the wrong bank
      // there does not mislabel a debug instruction, it puts a real value in
      // the wrong bank: answering "general" for a value a floating add goes on
      // to define leaves the add defining a fresh register and a copy between
      // the banks in front of it.  So ask what the defining instruction is,
      // the same question a phi asks of the values reaching it.
      const RegisterBank *RB = MRI.getRegBankOrNull(MO.getReg());
      bool IsFP = RB ? RB->getID() == Alpha::FPRRegBankID
                     : definedByFP(MO.getReg(), MRI);
      LLT Ty = MRI.getType(MO.getReg());
      unsigned Size = Ty.isValid() ? Ty.getSizeInBits().getKnownMinValue() : 64;
      if (Size > 64) {
        unsigned NumParts = divideCeil(Size, 64);
        if (NumParts > MaxWideDebugParts)
          return getInvalidInstructionMapping();
        Ops[I] = &getValueMapping(getWideDebugBreakDown(IsFP), NumParts);
        continue;
      }
      Ops[I] =
          &Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx];
    }
    return getInstructionMapping(DefaultMappingID, /*Cost=*/1,
                                 getOperandsMapping(Ops), NumOperands);
  }

  switch (Opc) {
  case G_ADD:
  case G_SUB:
  case G_MUL:
  case G_SDIV:
  case G_UDIV:
  case G_SREM:
  case G_UREM:
  case G_AND:
  case G_OR:
  case G_XOR:
  case G_SHL:
  case G_LSHR:
  case G_ASHR:
  case G_PTR_ADD:
    break;
  case G_SEXTLOAD:
  case G_ZEXTLOAD:
  case G_LOAD:
  case G_STORE: {
    Register ValReg = MI.getOperand(0).getReg();
    // An extending load is always an integer one: the extension is of a field
    // narrower than the register, and there is no floating operation that
    // reads such a thing.  Asking usedByFP about it would put a value the
    // selector reads with ldl or an extract into a floating register.  The
    // same goes for a store or load narrower than its value, which is what a
    // truncated bitcast of a double folds into: sts and stt write the whole of
    // a float or a double, and nothing writes a byte of one.
    bool FullWidth = cast<GLoadStore>(MI).getMemSizeInBits() ==
                     MRI.getType(ValReg).getSizeInBits();
    bool IsFP = !FullWidth       ? false
                : Opc == G_STORE ? definedByFP(ValReg, MRI)
                : Opc == G_LOAD  ? usedByFP(ValReg, MRI)
                                 : false;
    OperandsMapping = getOperandsMapping(
        {&Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx],
         &Alpha::ValueMappings[Alpha::GPR3OpsIdx]});
    break;
  }
  case G_PHI: {
    // Every incoming value shares the bank of the result, which is what a
    // copy-like instruction's single mapping says; it must not be repeated per
    // operand, and the count below has to stay at one to match it.
    //
    // Since they all share it, the decision has to account for both ends: a phi
    // merging a value that came out of a floating operation belongs in the
    // floating bank even if nothing downstream says so, or the two would
    // disagree and there would be no way to copy between them.
    bool IsFP = usedByFP(MI.getOperand(0).getReg(), MRI);
    for (unsigned I = 1, E = NumOperands; I < E && !IsFP; I += 2)
      IsFP = definedByFP(MI.getOperand(I).getReg(), MRI);
    OperandsMapping =
        &Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx];
    break;
  }
  case G_BR:
    OperandsMapping = getOperandsMapping({nullptr});
    break;
  case G_BRINDIRECT:
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx]});
    break;
  case G_BRCOND:
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr});
    break;
  case G_PREFETCH:
    // The address, then the read/write, locality and cache-type hints, which
    // are immediates.
    OperandsMapping = getOperandsMapping(
        {&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr, nullptr, nullptr});
    break;
  case G_BRJT:
    // The table address and the index are both integers; the jump-table index
    // in between them is not a register.
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr,
                            &Alpha::ValueMappings[Alpha::GPR3OpsIdx]});
    break;
  case G_ICMP:
    // The predicate operand carries no register.
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr,
                            &Alpha::ValueMappings[Alpha::GPR3OpsIdx],
                            &Alpha::ValueMappings[Alpha::GPR3OpsIdx]});
    break;
  case G_FADD:
  case G_FSUB:
  case G_FMUL:
  case G_FDIV:
    OperandsMapping = &Alpha::ValueMappings[Alpha::FPR3OpsIdx];
    break;
  case G_FCMP:
    // The answer is an integer, the values compared are not, and the predicate
    // carries no register.
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr,
                            &Alpha::ValueMappings[Alpha::FPR3OpsIdx],
                            &Alpha::ValueMappings[Alpha::FPR3OpsIdx]});
    break;
  case G_CONSTANT:
  case G_FRAME_INDEX:
  case G_GLOBAL_VALUE:
  case G_JUMP_TABLE:
  case G_BLOCK_ADDR:
  case G_CONSTANT_POOL:
    // What these produce comes from an immediate, a frame index or a symbol,
    // none of which is a register and none of which may be given a mapping.
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr});
    break;
  case G_INTTOPTR:
  case G_PTRTOINT:
  case G_ZEXT:
  case G_SEXT:
  case G_ANYEXT:
  case G_TRUNC:
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx],
                            &Alpha::ValueMappings[Alpha::GPR3OpsIdx]});
    break;
  case G_SELECT: {
    // The condition is an integer whichever bank the rest is in; the two values
    // and the result share a bank, decided from both ends as a phi's is, so
    // that choosing between two floating values is an fcmovne rather than a
    // round trip through memory.
    bool IsFP = usedByFP(MI.getOperand(0).getReg(), MRI) ||
                definedByFP(MI.getOperand(2).getReg(), MRI) ||
                definedByFP(MI.getOperand(3).getReg(), MRI);
    const ValueMapping *Val =
        &Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx];
    OperandsMapping = getOperandsMapping(
        {Val, &Alpha::ValueMappings[Alpha::GPR3OpsIdx], Val, Val});
    break;
  }
  case G_SITOFP:
    // The value crosses the banks; the instruction that does the moving is
    // built by the selector.
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::FPR3OpsIdx],
                            &Alpha::ValueMappings[Alpha::GPR3OpsIdx]});
    break;
  case G_FPTOSI:
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::GPR3OpsIdx],
                            &Alpha::ValueMappings[Alpha::FPR3OpsIdx]});
    break;
  case G_FPEXT:
  case G_FPTRUNC:
    OperandsMapping = &Alpha::ValueMappings[Alpha::FPR3OpsIdx];
    break;
  case G_FCONSTANT:
    OperandsMapping =
        getOperandsMapping({&Alpha::ValueMappings[Alpha::FPR3OpsIdx], nullptr});
    break;
  // All-integer operations, whose operands are all registers.
  case G_SMIN:
  case G_SMAX:
  case G_UMIN:
  case G_UMAX:
  case G_ABS:
  case G_BSWAP:
  case G_BITREVERSE:
  case G_CTLZ:
  case G_CTTZ:
  case G_CTPOP:
  case G_CTLZ_ZERO_POISON:
  case G_CTTZ_ZERO_POISON:
  case G_UMULH:
  case G_UADDO:
  case G_USUBO:
  case G_UADDE:
  case G_USUBE:
  case G_SADDO:
  case G_SSUBO:
  case G_SADDE:
  case G_SSUBE:
  case G_MERGE_VALUES:
  case G_UNMERGE_VALUES:
    break;
  // All-floating operations.
  case G_FNEG:
  case G_FABS:
  case G_FSQRT:
  case G_FCOPYSIGN:
    OperandsMapping = &Alpha::ValueMappings[Alpha::FPR3OpsIdx];
    break;
  // A bitcast is the one operation whose two ends may sit in different banks,
  // which is the whole reason it exists here.
  case G_BITCAST: {
    bool DstFP = usedByFP(MI.getOperand(0).getReg(), MRI);
    bool SrcFP = definedByFP(MI.getOperand(1).getReg(), MRI);
    OperandsMapping = getOperandsMapping(
        {&Alpha::ValueMappings[DstFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx],
         &Alpha::ValueMappings[SrcFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx]});
    break;
  }
  // A value with no computation behind it, and the barriers that pin one down,
  // belong wherever they are used -- the same question a phi asks.
  case G_IMPLICIT_DEF:
  case G_FREEZE:
  case G_CONSTANT_FOLD_BARRIER: {
    bool IsFP = usedByFP(MI.getOperand(0).getReg(), MRI);
    if (!IsFP && NumOperands > 1 && MI.getOperand(1).isReg())
      IsFP = definedByFP(MI.getOperand(1).getReg(), MRI);
    OperandsMapping =
        &Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx];
    if (NumOperands > 1)
      OperandsMapping = getOperandsMapping(
          {&Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx : Alpha::GPR3OpsIdx],
           &Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx
                                      : Alpha::GPR3OpsIdx]});
    else
      OperandsMapping =
          getOperandsMapping({&Alpha::ValueMappings[IsFP ? Alpha::FPR3OpsIdx
                                                         : Alpha::GPR3OpsIdx]});
    break;
  }
  // A read-modify-write and a compare-and-swap take an address and one or two
  // values, and give back the value that was read.  All of them are integer
  // registers: a floating-point atomic reaches here as an integer one, because
  // the loop that implements it operates on the bits.
  case G_ATOMICRMW_XCHG:
  case G_ATOMICRMW_ADD:
  case G_ATOMICRMW_SUB:
  case G_ATOMICRMW_AND:
  case G_ATOMICRMW_OR:
  case G_ATOMICRMW_XOR:
  case G_ATOMIC_CMPXCHG: {
    SmallVector<const ValueMapping *, 4> Ops(
        NumOperands, &Alpha::ValueMappings[Alpha::GPR3OpsIdx]);
    OperandsMapping = getOperandsMapping(Ops);
    break;
  }
  case G_INTRINSIC:
  case G_INTRINSIC_W_SIDE_EFFECTS: {
    // Only the ones the selector answers.  Any other intrinsic is left without
    // a mapping so that the function goes to the SelectionDAG path, which is
    // where an unhandled one would end up in any case.
    Intrinsic::ID ID = cast<GIntrinsic>(MI).getIntrinsicID();
    if (Intrinsic::getBaseName(ID).starts_with("llvm.alpha.")) {
      // Alpha's own, which name an instruction each.  Every register operand
      // is a quadword or a pointer, and the intrinsic's number is not a
      // register.
      SmallVector<const ValueMapping *, 4> Ops;
      for (const MachineOperand &MO : MI.operands())
        Ops.push_back(MO.isReg() ? &Alpha::ValueMappings[Alpha::GPR3OpsIdx]
                                 : nullptr);
      OperandsMapping = getOperandsMapping(Ops);
      break;
    }
    if (MI.getOpcode() == G_INTRINSIC && ID == Intrinsic::thread_pointer) {
      // The destination, and the intrinsic's number.
      OperandsMapping = getOperandsMapping(
          {&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr});
      break;
    }
    if (MI.getOpcode() != G_INTRINSIC ||
        (ID != Intrinsic::returnaddress && ID != Intrinsic::frameaddress))
      return getInvalidInstructionMapping();
    // Past the destination the operands are the intrinsic's own number and a
    // depth, neither of which is a register.
    OperandsMapping = getOperandsMapping(
        {&Alpha::ValueMappings[Alpha::GPR3OpsIdx], nullptr, nullptr});
    break;
  }
  // The ordering carries no register.
  case G_FENCE:
    OperandsMapping = getOperandsMapping({nullptr, nullptr});
    break;
  // The marker at the head of a block an invoke may throw out of.  It has no
  // operands, so the mapping named above is never consulted -- but one has to
  // be returned all the same, because an opcode left without a mapping fails
  // the whole function, which is what sent every function with a C++ exception
  // edge to the SelectionDAG path.
  case G_INVOKE_REGION_START:
    break;
  default:
    return getInvalidInstructionMapping();
  }

  // A copy-like instruction (a copy or a phi) carries one mapping covering all
  // of its operands rather than one per operand.
  if (MI.isCopy() || MI.isPHI())
    NumOperands = 1;

  return getInstructionMapping(DefaultMappingID, /*Cost=*/1, OperandsMapping,
                               NumOperands);
}
