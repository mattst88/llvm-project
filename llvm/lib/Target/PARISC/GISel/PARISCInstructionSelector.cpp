//===-- PARISCInstructionSelector.cpp -------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the targeting of the InstructionSelector class for
// PA-RISC.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCRegisterBankInfo.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/CodeGen/GlobalISel/GIMatchTableExecutorImpl.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelector.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/GlobalISel/Utils.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/Support/Debug.h"

#define DEBUG_TYPE "parisc-isel"

using namespace llvm;

namespace {

#define GET_GLOBALISEL_PREDICATE_BITSET
#include "PARISCGenGlobalISel.inc"
#undef GET_GLOBALISEL_PREDICATE_BITSET

class PARISCInstructionSelector : public InstructionSelector {
public:
  PARISCInstructionSelector(const PARISCTargetMachine &TM,
                            const PARISCSubtarget &STI,
                            const PARISCRegisterBankInfo &RBI);

  bool select(MachineInstr &MI) override;
  static const char *getName() { return DEBUG_TYPE; }

private:
  bool selectImpl(MachineInstr &MI, CodeGenCoverage &CoverageInfo) const;

  /// Give every virtual register a class so the verifier and the register
  /// allocator can work with what selection leaves behind.
  bool constrainGenericOperands(MachineInstr &MI) const;

  /// Whether \p Reg is, or has been placed in, a floating-point register.
  bool isFPR(Register Reg) const;

  /// The generic opcodes the table cannot express, because the instruction
  /// they need takes its shape from the value rather than from the operands.
  bool selectConstant(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectFrameIndex(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectCopyAcrossFiles(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectWords(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectPtrAdd(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectDynStackAlloc(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectICmp(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectSelect(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectBrCond(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectExt(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectShift(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectVariableShift(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectFunnelShift(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectGlobalValue(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectCarryOp(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  bool selectFCmp(MachineInstr &MI, MachineRegisterInfo &MRI) const;

  /// Materialize \p Val into a fresh register, using the shortest form that
  /// holds it.  Returns the register.
  Register materializeConstant(MachineIRBuilder &MIB, int64_t Val) const;

  /// %r0 when \p Reg is the constant zero, which a comparison can read
  /// without a register of its own; otherwise \p Reg.
  Register zeroAsR0(Register Reg, const MachineRegisterInfo &MRI) const;

  /// If \p Cond is a comparison, the branch completer and operands that test
  /// it directly; otherwise ones that test \p Cond against zero.
  unsigned foldCondition(Register Cond, const MachineRegisterInfo &MRI,
                         Register &LHS, Register &RHS) const;

  /// The low word of doubleword register \p Reg, for a word comparison; a word
  /// register is its own.
  Register wordOf(MachineIRBuilder &MIB, Register Reg) const;

  /// Fold a constant added to \p MI's address into its displacement, if \p MI
  /// is a load or store with none and the constant fits.
  void foldAddressOffset(MachineInstr &MI, MachineRegisterInfo &MRI) const;
  void foldAddressIndex(MachineInstr &MI, Register Addr, MachineInstr *Copy,
                        MachineRegisterInfo &MRI) const;

  const PARISCTargetMachine &TM;
  const PARISCSubtarget &STI;
  const PARISCInstrInfo &TII;
  const PARISCRegisterInfo &TRI;
  const PARISCRegisterBankInfo &RBI;

#define GET_GLOBALISEL_PREDICATES_DECL
#include "PARISCGenGlobalISel.inc"
#undef GET_GLOBALISEL_PREDICATES_DECL

#define GET_GLOBALISEL_TEMPORARIES_DECL
#include "PARISCGenGlobalISel.inc"
#undef GET_GLOBALISEL_TEMPORARIES_DECL
};

} // end anonymous namespace

#define GET_GLOBALISEL_IMPL
#include "PARISCGenGlobalISel.inc"
#undef GET_GLOBALISEL_IMPL

PARISCInstructionSelector::PARISCInstructionSelector(
    const PARISCTargetMachine &TM, const PARISCSubtarget &STI,
    const PARISCRegisterBankInfo &RBI)
    : TM(TM), STI(STI), TII(*STI.getInstrInfo()), TRI(*STI.getRegisterInfo()),
      RBI(RBI),
#define GET_GLOBALISEL_PREDICATES_INIT
#include "PARISCGenGlobalISel.inc"
#undef GET_GLOBALISEL_PREDICATES_INIT
#define GET_GLOBALISEL_TEMPORARIES_INIT
#include "PARISCGenGlobalISel.inc"
#undef GET_GLOBALISEL_TEMPORARIES_INIT
{
}

bool PARISCInstructionSelector::isFPR(Register Reg) const {
  if (Reg.isPhysical())
    return PARISC::FPR32RegClass.contains(Reg) ||
           PARISC::FPR64RegClass.contains(Reg);
  const MachineRegisterInfo &MRI = MF->getRegInfo();
  if (const RegisterBank *RB = MRI.getRegBankOrNull(Reg))
    return RB->getID() == PARISC::FPRRegBankID;
  if (const TargetRegisterClass *RC = MRI.getRegClassOrNull(Reg))
    return PARISC::FPR32RegClass.hasSubClassEq(RC) ||
           PARISC::FPR64RegClass.hasSubClassEq(RC);
  return false;
}

bool PARISCInstructionSelector::constrainGenericOperands(
    MachineInstr &MI) const {
  MachineFunction &MF = *MI.getParent()->getParent();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  for (MachineOperand &MO : MI.operands()) {
    if (!MO.isReg() || !MO.getReg().isVirtual())
      continue;
    if (MRI.getRegClassOrNull(MO.getReg()))
      continue;

    LLT Ty = MRI.getType(MO.getReg());
    const RegisterBank *RB = MRI.getRegBankOrNull(MO.getReg());
    const TargetRegisterClass *RC = nullptr;
    if (RB && RB->getID() == PARISC::FPRRegBankID)
      RC = Ty.getSizeInBits() == 64 ? &PARISC::FPR64RegClass
                                    : &PARISC::FPR32RegClass;
    else if (STI.isWide())
      RC = &PARISC::GPRC64RegClass;
    else
      RC = Ty.getSizeInBits() == 64 ? &PARISC::GR64RegClass
                                    : &PARISC::GPRCRegClass;
    MRI.setRegClass(MO.getReg(), RC);
  }
  return true;
}

// Which compare-and-branch carries a given predicate.  PA-RISC has the less
// half of each pair only, so the greater ones are the same instruction with
// the operands the other way round.  Wide, the doubleword cmpb,* forms
// compare all 64 bits; comb would look at the low 32 only.
static unsigned combForPredicate(CmpInst::Predicate P, bool Wide,
                                 bool &SwapOps) {
  SwapOps = false;
  switch (P) {
  case CmpInst::ICMP_EQ:
    return Wide ? PARISC::CMPB_D_EQ : PARISC::COMB_EQ;
  case CmpInst::ICMP_NE:
    return Wide ? PARISC::CMPB_D_NE : PARISC::COMB_NE;
  case CmpInst::ICMP_SLT:
    return Wide ? PARISC::CMPB_D_LT : PARISC::COMB_LT;
  case CmpInst::ICMP_SLE:
    return Wide ? PARISC::CMPB_D_LE : PARISC::COMB_LE;
  case CmpInst::ICMP_SGT:
    SwapOps = true;
    return Wide ? PARISC::CMPB_D_LT : PARISC::COMB_LT;
  case CmpInst::ICMP_SGE:
    SwapOps = true;
    return Wide ? PARISC::CMPB_D_LE : PARISC::COMB_LE;
  case CmpInst::ICMP_ULT:
    return Wide ? PARISC::CMPB_D_ULT : PARISC::COMB_ULT;
  case CmpInst::ICMP_ULE:
    return Wide ? PARISC::CMPB_D_ULE : PARISC::COMB_ULE;
  case CmpInst::ICMP_UGT:
    SwapOps = true;
    return Wide ? PARISC::CMPB_D_ULT : PARISC::COMB_ULT;
  case CmpInst::ICMP_UGE:
    SwapOps = true;
    return Wide ? PARISC::CMPB_D_ULE : PARISC::COMB_ULE;
  default:
    return 0;
  }
}

// Wide, an i32 comparison arrives as a doubleword one between values extended
// from their low words.  When both are, in a way that suits the predicate, the
// word compare-and-branch gives the same answer on the low words without the
// extends, as the DAG's does.  Returns that opcode, with \p LHS and \p RHS
// moved to the unextended values, or 0.
static unsigned narrowCompareBranch(unsigned Comb, Register &LHS, Register &RHS,
                                    const MachineRegisterInfo &MRI) {
  unsigned Narrow;
  bool Signed = false;
  switch (Comb) {
  case PARISC::CMPB_D_EQ:
    Narrow = PARISC::COMB_EQ;
    break;
  case PARISC::CMPB_D_NE:
    Narrow = PARISC::COMB_NE;
    break;
  case PARISC::CMPB_D_LT:
    Narrow = PARISC::COMB_LT;
    Signed = true;
    break;
  case PARISC::CMPB_D_LE:
    Narrow = PARISC::COMB_LE;
    Signed = true;
    break;
  case PARISC::CMPB_D_ULT:
    Narrow = PARISC::COMB_ULT;
    break;
  case PARISC::CMPB_D_ULE:
    Narrow = PARISC::COMB_ULE;
    break;
  default:
    return 0;
  }

  // Sign extension keeps unsigned order as well as signed, so it suits every
  // predicate; zero extension suits all but the signed ones.
  enum : unsigned { SExt = 1, ZExt = 2 };
  auto Classify = [&](Register R, Register &Src) -> unsigned {
    Src = R;
    if (!R.isVirtual())
      return SExt | ZExt; // %r0
    if (std::optional<int64_t> C = getIConstantVRegSExtVal(R, MRI))
      return (isInt<32>(*C) ? SExt : 0) | (isUInt<32>(*C) ? ZExt : 0);
    const MachineInstr *Def = MRI.getVRegDef(R);
    if (Def->getOpcode() == TargetOpcode::G_SEXT_INREG &&
        Def->getOperand(2).getImm() == 32) {
      Src = Def->getOperand(1).getReg();
      return SExt;
    }
    if (Def->getOpcode() == TargetOpcode::G_AND) {
      std::optional<int64_t> M =
          getIConstantVRegSExtVal(Def->getOperand(2).getReg(), MRI);
      if (M && *M == 0xffffffff) {
        Src = Def->getOperand(1).getReg();
        return ZExt;
      }
    }
    // A word value the legalizer left alone, such as a setjmp result.
    if ((Def->getOpcode() == TargetOpcode::G_SEXT ||
         Def->getOpcode() == TargetOpcode::G_ZEXT) &&
        MRI.getType(Def->getOperand(1).getReg()) == LLT::scalar(32)) {
      Src = Def->getOperand(1).getReg();
      return Def->getOpcode() == TargetOpcode::G_SEXT ? SExt : ZExt;
    }
    return 0;
  };
  Register L, R;
  unsigned Kinds = Classify(LHS, L) & Classify(RHS, R);
  if (Signed)
    Kinds &= SExt;
  if (!Kinds)
    return 0;
  LHS = L;
  RHS = R;
  return Narrow;
}

Register PARISCInstructionSelector::materializeConstant(MachineIRBuilder &MIB,
                                                        int64_t Val) const {
  MachineRegisterInfo &MRI = *MIB.getMRI();
  const bool Wide = STI.isWide();
  const TargetRegisterClass &RC =
      Wide ? PARISC::GPRC64RegClass : PARISC::GPRCRegClass;
  Register Dst = MRI.createVirtualRegister(&RC);

  // Zero is %r0, which reads as zero wherever it is used.
  if (Val == 0) {
    MIB.buildCopy(Dst, Register(PARISC::R0));
    return Dst;
  }

  // ldo reaches a signed fourteen bits from %r0.
  if (isInt<14>(Val)) {
    auto I = MIB.buildInstr(Wide ? PARISC::LDO64 : PARISC::LDO, {Dst}, {})
                 .addReg(PARISC::R0)
                 .addImm(Val);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    return Dst;
  }

  // Otherwise ldil takes the bits above the split and ldo the eleven below.
  // ldil sign-extends its result, so splitting the value as unsigned keeps
  // the intermediate's top bit equal to the value's own and the extension
  // lands where it should for negative values too.
  uint32_t U = static_cast<uint32_t>(Val);
  Register Hi = MRI.createVirtualRegister(&RC);
  auto IHi = MIB.buildInstr(Wide ? PARISC::LDIL64 : PARISC::LDIL, {Hi}, {})
                 .addImm((U >> 11) & 0x1FFFFF);
  constrainSelectedInstRegOperands(*IHi, TII, TRI, RBI);
  // ldil alone when the low bits are zero.
  if ((U & 0x7FF) == 0)
    return Hi;
  auto ILo = MIB.buildInstr(Wide ? PARISC::LDO64 : PARISC::LDO, {Dst}, {})
                 .addReg(Hi)
                 .addImm(U & 0x7FF);
  constrainSelectedInstRegOperands(*ILo, TII, TRI, RBI);
  return Dst;
}

bool PARISCInstructionSelector::selectConstant(MachineInstr &MI,
                                               MachineRegisterInfo &MRI) const {
  const MachineOperand &Imm = MI.getOperand(1);
  if (!Imm.isCImm())
    return false;
  int64_t Val = Imm.getCImm()->getSExtValue();

  MachineIRBuilder MIB(MI);
  Register Src;
  if (isInt<32>(Val)) {
    Src = materializeConstant(MIB, Val);
  } else {
    // Wide, beyond what ldil/ldo reach: build the high word, move it up, and
    // add the low word sign-extended.  The high word takes one more when the
    // low word is negative, to cancel what its extension subtracts.  A value
    // whose high word is zero is just the low word zero-extended.
    assert(STI.isWide() && "a narrow constant is at most a word");
    uint64_t U = static_cast<uint64_t>(Val);
    int32_t Lo = static_cast<int32_t>(U);
    int32_t Hi = static_cast<int32_t>((U >> 32) + (Lo < 0));
    Src = MRI.createVirtualRegister(&PARISC::GPRC64RegClass);
    if ((U >> 32) == 0) {
      auto Z = MIB.buildInstr(PARISC::ZEXTD32, {Src},
                              {materializeConstant(MIB, Lo)});
      constrainSelectedInstRegOperands(*Z, TII, TRI, RBI);
      auto Copy = MIB.buildCopy(MI.getOperand(0).getReg(), Src);
      constrainGenericOperands(*Copy);
      MI.eraseFromParent();
      return true;
    }
    auto Sh = MIB.buildInstr(PARISC::DEPDZ64, {&PARISC::GPRC64RegClass},
                             {materializeConstant(MIB, Hi)})
                  .addImm(31)
                  .addImm(32);
    constrainSelectedInstRegOperands(*Sh, TII, TRI, RBI);
    if (Lo == 0) {
      MIB.buildCopy(Src, Sh);
    } else if (isInt<14>(Lo)) {
      auto Ldo = MIB.buildInstr(PARISC::LDO64, {Src}, {Sh}).addImm(Lo);
      constrainSelectedInstRegOperands(*Ldo, TII, TRI, RBI);
    } else {
      auto Add = MIB.buildInstr(PARISC::ADDL64, {Src},
                                {Sh, materializeConstant(MIB, Lo)});
      constrainSelectedInstRegOperands(*Add, TII, TRI, RBI);
    }
  }
  // The result may have been left with only a bank by a user that was turned
  // into a copy in place, such as a G_TRUNC; the copy folding at the end of
  // selection needs a class on both sides.
  auto Copy = MIB.buildCopy(MI.getOperand(0).getReg(), Src);
  constrainGenericOperands(*Copy);
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectFrameIndex(
    MachineInstr &MI, MachineRegisterInfo &MRI) const {
  // The offset from the frame register is not known until the frame is laid
  // out, so leave an ldo for eliminateFrameIndex to rewrite.
  MI.setDesc(TII.get(STI.isWide() ? PARISC::LDO64 : PARISC::LDO));
  MI.addOperand(MachineOperand::CreateImm(0));
  return constrainGenericOperands(MI);
}

bool PARISCInstructionSelector::selectCopyAcrossFiles(
    MachineInstr &MI, MachineRegisterInfo &MRI) const {
  // There is no move between the general and the floating-point registers, so
  // the value is stored from one file and loaded into the other, as the
  // SelectionDAG path does a bitcast between them.
  Register Dst = MI.getOperand(0).getReg();
  Register Src = MI.getOperand(1).getReg();
  // An inline asm operand's register has a class but no type.
  Register V = Dst.isVirtual() ? Dst : Src;
  unsigned Size = V.isVirtual() && MRI.getType(V).isValid()
                      ? MRI.getType(V).getSizeInBits()
                      : TRI.getRegSizeInBits(V, MRI);
  const bool IsWide = STI.isWide();
  if (Size != 32 && Size != 64)
    return false;
  // Narrow, a doubleword in the general registers is a register pair, which
  // crosses a word at a time, the high word at the lower address.
  const bool Pair = Size == 64 && !IsWide;

  auto Access = [&](bool FP, bool Store, const TargetRegisterClass *&RC) {
    if (FP) {
      RC = Size == 64 ? &PARISC::FPR64RegClass : &PARISC::FPR32RegClass;
      if (Size == 64)
        return Store ? PARISC::FSTDS : PARISC::FLDDS;
      return Store ? PARISC::FSTWS : PARISC::FLDWS;
    }
    if (!IsWide) {
      RC = Pair ? &PARISC::GR64RegClass : &PARISC::GPRCRegClass;
      return Store ? PARISC::STW : PARISC::LDW;
    }
    RC = &PARISC::GPRC64RegClass;
    if (Size == 64)
      return Store ? PARISC::STD : PARISC::LDD;
    return Store ? PARISC::STW64 : PARISC::LDW64;
  };
  const TargetRegisterClass *SrcRC, *DstRC;
  unsigned StOpc = Access(isFPR(Src), /*Store=*/true, SrcRC);
  unsigned LdOpc = Access(isFPR(Dst), /*Store=*/false, DstRC);
  if (Src.isVirtual() && !RBI.constrainGenericRegister(Src, *SrcRC, MRI))
    return false;
  if (Dst.isVirtual() && !RBI.constrainGenericRegister(Dst, *DstRC, MRI))
    return false;

  MachineFunction &MF = *MI.getMF();
  Align A(Size / 8);
  int FI = MF.getFrameInfo().CreateStackObject(Size / 8, A, false);
  MF.getInfo<PARISCMachineFunctionInfo>()->addTransferFI(FI);
  MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FI);
  MachineBasicBlock &MBB = *MI.getParent();
  const DebugLoc &DL = MI.getDebugLoc();
  auto Store = [&](Register Reg, unsigned SubReg, unsigned Offset,
                   unsigned Bits) {
    BuildMI(MBB, MI, DL, TII.get(StOpc))
        .addReg(Reg, {}, SubReg)
        .addFrameIndex(FI)
        .addImm(Offset)
        .addMemOperand(MF.getMachineMemOperand(
            PtrInfo.getWithOffset(Offset), MachineMemOperand::MOStore,
            LLT::scalar(Bits), commonAlignment(A, Offset)));
  };
  auto Load = [&](Register Reg, unsigned Offset, unsigned Bits) {
    BuildMI(MBB, MI, DL, TII.get(LdOpc), Reg)
        .addFrameIndex(FI)
        .addImm(Offset)
        .addMemOperand(MF.getMachineMemOperand(
            PtrInfo.getWithOffset(Offset), MachineMemOperand::MOLoad,
            LLT::scalar(Bits), commonAlignment(A, Offset)));
  };
  if (Pair && !isFPR(Src)) {
    Store(Src, sub_hi, 0, 32);
    Store(Src, sub_lo, 4, 32);
  } else {
    Store(Src, 0, 0, Size);
  }
  if (Pair && !isFPR(Dst)) {
    Register Hi = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
    Register Lo = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
    Load(Hi, 0, 32);
    Load(Lo, 4, 32);
    BuildMI(MBB, MI, DL, TII.get(TargetOpcode::REG_SEQUENCE), Dst)
        .addReg(Hi)
        .addImm(sub_hi)
        .addReg(Lo)
        .addImm(sub_lo);
  } else {
    Load(Dst, 0, Size);
  }
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectWords(MachineInstr &MI,
                                            MachineRegisterInfo &MRI) const {
  // The words of a double meet the general registers in memory, the high word
  // at the lower address.
  bool Merge = MI.getOpcode() == TargetOpcode::G_MERGE_VALUES;
  Register Whole = MI.getOperand(Merge ? 0 : 2).getReg();
  Register Lo = MI.getOperand(Merge ? 1 : 0).getReg();
  Register Hi = MI.getOperand(Merge ? 2 : 1).getReg();
  // Narrow, an inline asm operand's doubleword is a general register pair,
  // the high word in the even register.
  if (!STI.isWide() && !isFPR(Whole) && !isFPR(Lo) && !isFPR(Hi)) {
    if (!RBI.constrainGenericRegister(Whole, PARISC::GR64RegClass, MRI) ||
        !RBI.constrainGenericRegister(Lo, PARISC::GPRCRegClass, MRI) ||
        !RBI.constrainGenericRegister(Hi, PARISC::GPRCRegClass, MRI))
      return false;
    MachineIRBuilder MIB(MI);
    if (Merge)
      MIB.buildInstr(TargetOpcode::REG_SEQUENCE, {Whole}, {})
          .addUse(Hi)
          .addImm(sub_hi)
          .addUse(Lo)
          .addImm(sub_lo);
    else {
      MIB.buildInstr(TargetOpcode::COPY, {Hi}, {}).addUse(Whole, {}, sub_hi);
      MIB.buildInstr(TargetOpcode::COPY, {Lo}, {}).addUse(Whole, {}, sub_lo);
    }
    MI.eraseFromParent();
    return true;
  }
  if (!isFPR(Whole) || isFPR(Lo) || isFPR(Hi) ||
      !RBI.constrainGenericRegister(Whole, PARISC::FPR64RegClass, MRI) ||
      !RBI.constrainGenericRegister(Lo, PARISC::GPRCRegClass, MRI) ||
      !RBI.constrainGenericRegister(Hi, PARISC::GPRCRegClass, MRI))
    return false;

  MachineFunction &MF = *MI.getMF();
  int FI = MF.getFrameInfo().CreateStackObject(8, Align(8), false);
  MF.getInfo<PARISCMachineFunctionInfo>()->addTransferFI(FI);
  MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FI);
  MachineBasicBlock &MBB = *MI.getParent();
  const DebugLoc &DL = MI.getDebugLoc();
  auto Access = [&](unsigned Opc, Register Reg, bool Store, unsigned Offset) {
    unsigned Size = Offset || Opc == PARISC::STW || Opc == PARISC::LDW ? 4 : 8;
    auto MIB = Store ? BuildMI(MBB, MI, DL, TII.get(Opc)).addReg(Reg)
                     : BuildMI(MBB, MI, DL, TII.get(Opc), Reg);
    MIB.addFrameIndex(FI).addImm(Offset).addMemOperand(MF.getMachineMemOperand(
        PtrInfo.getWithOffset(Offset),
        Store ? MachineMemOperand::MOStore : MachineMemOperand::MOLoad,
        LLT::scalar(Size * 8), Align(Size)));
  };
  if (Merge) {
    Access(PARISC::STW, Hi, /*Store=*/true, 0);
    Access(PARISC::STW, Lo, /*Store=*/true, 4);
    Access(PARISC::FLDDS, Whole, /*Store=*/false, 0);
  } else {
    Access(PARISC::FSTDS, Whole, /*Store=*/true, 0);
    Access(PARISC::LDW, Hi, /*Store=*/false, 0);
    Access(PARISC::LDW, Lo, /*Store=*/false, 4);
  }
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectPtrAdd(MachineInstr &MI,
                                             MachineRegisterInfo &MRI) const {
  // A small constant is ldo's displacement.  Otherwise add,l, which like ldo
  // does not write the carry bit, which is what a pointer wants: the plain
  // add would clobber a carry the surrounding code may still need.
  std::optional<int64_t> Off =
      getIConstantVRegSExtVal(MI.getOperand(2).getReg(), MRI);
  if (Off && isInt<14>(*Off)) {
    MachineIRBuilder MIB(MI);
    auto I = MIB.buildInstr(STI.isWide() ? PARISC::LDO64 : PARISC::LDO,
                            {MI.getOperand(0)}, {MI.getOperand(1)})
                 .addImm(*Off);
    MI.eraseFromParent();
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    return true;
  }
  // An index scaled by two, four or eight is sh1add..sh3add, as for an add.
  MachineInstr *Shl =
      getOpcodeDef(TargetOpcode::G_SHL, MI.getOperand(2).getReg(), MRI);
  std::optional<int64_t> Sa =
      Shl ? getIConstantVRegSExtVal(Shl->getOperand(2).getReg(), MRI)
          : std::nullopt;
  if (Sa && *Sa >= 1 && *Sa <= 3) {
    MachineIRBuilder MIB(MI);
    auto I =
        MIB.buildInstr(STI.isWide() ? PARISC::SHLADD_L64 : PARISC::SHLADD_L,
                       {MI.getOperand(0)}, {Shl->getOperand(1)})
            .addImm(*Sa)
            .add(MI.getOperand(1))
            .addImm(0);
    MI.eraseFromParent();
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    return true;
  }
  MI.setDesc(TII.get(STI.isWide() ? PARISC::ADDL64 : PARISC::ADDL));
  return constrainGenericOperands(MI);
}

bool PARISCInstructionSelector::selectDynStackAlloc(
    MachineInstr &MI, MachineRegisterInfo &MRI) const {
  // The stack grows upward, so %sp moves up by the size.  The block starts
  // below the frame marker and argument words of the calls made from here,
  // which sit just below %sp; DYNALLOC_ADDR is resolved to that offset once
  // the call frames are known, as on the SelectionDAG path.
  //
  // The IRTranslator has already rounded the size up to the stack alignment,
  // and the block's start is aligned as well as %sp is.  A block that needs
  // more is placed at the start rounded up, which can be up to the difference
  // further on, so %sp moves that much more.
  const bool IsWide = STI.isWide();
  const TargetRegisterClass &RC =
      IsWide ? PARISC::GPRC64RegClass : PARISC::GPRCRegClass;
  const unsigned AddL = IsWide ? PARISC::ADDL64 : PARISC::ADDL;
  Register SP = STI.getTargetLowering()->getStackPointerRegisterToSaveRestore();
  Align StackAlign = STI.getFrameLowering()->getStackAlign();
  MaybeAlign A(MI.getOperand(2).getImm());
  bool Realign = A && *A > StackAlign;
  MachineIRBuilder MIB(MI);

  auto Build = [&](unsigned Opc, Register Dst, ArrayRef<Register> Srcs) {
    auto I = MIB.buildInstr(Opc, {Dst}, {});
    for (Register R : Srcs)
      I.addReg(R);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    return Dst;
  };
  auto NewReg = [&] { return MRI.createVirtualRegister(&RC); };

  Register Size = MI.getOperand(1).getReg();
  if (Realign)
    Size = Build(
        AddL, NewReg(),
        {Size, materializeConstant(MIB, A->value() - StackAlign.value())});
  Register OldSP = Build(TargetOpcode::COPY, NewReg(), {SP});
  Build(TargetOpcode::COPY, SP, {Build(AddL, NewReg(), {OldSP, Size})});

  Register Dst = MI.getOperand(0).getReg();
  Register Addr =
      Build(IsWide ? PARISC::DYNALLOC_ADDR64 : PARISC::DYNALLOC_ADDR,
            Realign ? NewReg() : Dst, {OldSP});
  if (Realign) {
    Addr =
        Build(AddL, NewReg(), {Addr, materializeConstant(MIB, A->value() - 1)});
    Build(IsWide ? PARISC::AND64 : PARISC::AND, Dst,
          {Addr, materializeConstant(MIB, -(int64_t)A->value())});
  }
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectExt(MachineInstr &MI,
                                          MachineRegisterInfo &MRI) const {
  Register Dst = MI.getOperand(0).getReg();
  Register Src = MI.getOperand(1).getReg();
  unsigned SrcBits = MRI.getType(Src).getSizeInBits();
  unsigned DstBits = STI.isWide() ? 64 : 32;
  if (SrcBits >= DstBits)
    return false;

  // An extract names the bit the field ends at and how long it is, counting
  // from the left, so the low SrcBits of the register are (DstBits - 1, len).
  MachineIRBuilder MIB(MI);
  bool Signed = MI.getOpcode() == TargetOpcode::G_SEXT;
  unsigned Opc;
  if (STI.isWide())
    Opc = Signed ? PARISC::EXTRDS64 : PARISC::EXTRDU64;
  else
    Opc = Signed ? PARISC::EXTR : PARISC::EXTRU;
  auto I =
      MIB.buildInstr(Opc, {Dst}, {Src}).addImm(DstBits - 1).addImm(SrcBits);
  constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  MI.eraseFromParent();
  return true;
}

// A shift by a register goes through the shift-amount register: load SAR,
// then use the variable form of the deposit or extract.  SAR is named in the
// instructions' Defs and Uses, so the pair cannot drift apart.
bool PARISCInstructionSelector::selectVariableShift(
    MachineInstr &MI, MachineRegisterInfo &MRI) const {
  const bool Wide = STI.isWide();
  Register Dst = MI.getOperand(0).getReg();
  Register Src = MI.getOperand(1).getReg();
  Register Amt = MI.getOperand(2).getReg();
  MachineIRBuilder MIB(MI);

  unsigned MtsarOpc, ShiftOpc;
  switch (MI.getOpcode()) {
  case TargetOpcode::G_SHL:
    // Left by n is a deposit at SAR counted from the other end, so the wide
    // form has its own move-to-SAR that complements the amount, and the narrow
    // one computes 31 - n first.
    MtsarOpc = Wide ? PARISC::MTSARCM : PARISC::MTSAR;
    ShiftOpc = Wide ? PARISC::DEPDZV64 : PARISC::ZVDEP;
    break;
  case TargetOpcode::G_LSHR:
    MtsarOpc = Wide ? PARISC::MTSAR64 : PARISC::MTSAR;
    ShiftOpc = Wide ? PARISC::SHRPD64 : PARISC::VSHD;
    break;
  case TargetOpcode::G_ASHR:
    // A signed extract ends at SAR, which counts from the left, so right by n
    // needs the complement too, as for a left shift.
    MtsarOpc = Wide ? PARISC::MTSARCM : PARISC::MTSAR;
    ShiftOpc = Wide ? PARISC::EXTRDSV64 : PARISC::VEXTRS;
    break;
  default:
    return false;
  }

  Register SarIn = Amt;
  if (!Wide && MI.getOpcode() != TargetOpcode::G_LSHR) {
    Register Tmp = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
    auto Sub = MIB.buildInstr(PARISC::SUBI, {Tmp}, {}).addImm(31).addReg(Amt);
    constrainSelectedInstRegOperands(*Sub, TII, TRI, RBI);
    SarIn = Tmp;
  }

  auto Mts = MIB.buildInstr(MtsarOpc).addReg(SarIn);
  constrainSelectedInstRegOperands(*Mts, TII, TRI, RBI);
  auto Sh = MIB.buildInstr(ShiftOpc, {Dst}, {Src});
  constrainSelectedInstRegOperands(*Sh, TII, TRI, RBI);
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectShift(MachineInstr &MI,
                                            MachineRegisterInfo &MRI) const {
  auto Amt = getIConstantVRegValWithLookThrough(MI.getOperand(2).getReg(), MRI);
  if (!Amt)
    return selectVariableShift(MI, MRI);

  const bool Wide = STI.isWide();
  const unsigned Bits = Wide ? 64 : 32;
  unsigned N = Amt->Value.getZExtValue() & (Bits - 1);
  Register Dst = MI.getOperand(0).getReg();
  Register Src = MI.getOperand(1).getReg();

  MachineIRBuilder MIB(MI);
  if (N == 0) {
    MIB.buildCopy(Dst, Src);
    MI.eraseFromParent();
    return true;
  }

  switch (MI.getOpcode()) {
  case TargetOpcode::G_SHL:
    // A left shift is a deposit at a lower position with the bits that fall
    // off the top left out.
    {
      auto I =
          MIB.buildInstr(Wide ? PARISC::DEPDZ64 : PARISC::ZDEP, {Dst}, {Src})
              .addImm(Bits - 1 - N)
              .addImm(Bits - N);
      constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    }
    break;
  case TargetOpcode::G_LSHR: {
    auto I =
        MIB.buildInstr(Wide ? PARISC::EXTRDU64 : PARISC::EXTRU, {Dst}, {Src})
            .addImm(Bits - 1 - N)
            .addImm(Bits - N);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  } break;
  case TargetOpcode::G_ASHR: {
    auto I =
        MIB.buildInstr(Wide ? PARISC::EXTRDS64 : PARISC::EXTR, {Dst}, {Src})
            .addImm(Bits - 1 - N)
            .addImm(Bits - N);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  } break;
  default:
    return false;
  }
  MI.eraseFromParent();
  return true;
}

// A right funnel shift is shd (shrpd for a doubleword) of the pair, as on the
// SelectionDAG path: a constant amount is in the instruction, and a variable
// one goes through %sar, of which a word shift uses only the low five bits.
// The post-legalizer combiner forms one by a constant from the or of a word
// shifted left and one shifted right that a narrowed doubleword shift leaves.
bool PARISCInstructionSelector::selectFunnelShift(
    MachineInstr &MI, MachineRegisterInfo &MRI) const {
  const bool Wide = STI.isWide();
  const unsigned Bits = Wide ? 64 : 32;
  Register Dst = MI.getOperand(0).getReg();
  Register A = MI.getOperand(1).getReg(), B = MI.getOperand(2).getReg();
  Register AmtReg = MI.getOperand(3).getReg();
  MachineIRBuilder MIB(MI);
  auto Amt = getIConstantVRegValWithLookThrough(AmtReg, MRI);
  if (!Amt) {
    auto Mts =
        MIB.buildInstr(Wide ? PARISC::MTSAR64 : PARISC::MTSAR).addReg(AmtReg);
    constrainSelectedInstRegOperands(*Mts, TII, TRI, RBI);
    auto Sh = MIB.buildInstr(Wide ? PARISC::SHRPD64_SAR : PARISC::VSHDP, {Dst},
                             {A, B});
    constrainSelectedInstRegOperands(*Sh, TII, TRI, RBI);
    MI.eraseFromParent();
    return true;
  }
  unsigned N = Amt->Value.getZExtValue() & (Bits - 1);
  if (N == 0) {
    MIB.buildCopy(Dst, B);
  } else {
    auto I =
        MIB.buildInstr(Wide ? PARISC::SHRPD64_I : PARISC::SHD, {Dst}, {A, B})
            .addImm(N);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  }
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectGlobalValue(
    MachineInstr &MI, MachineRegisterInfo &MRI) const {
  const MachineOperand &GV = MI.getOperand(1);
  const bool Wide = STI.isWide();
  MachineIRBuilder MIB(MI);

  // A global's address comes from the linkage table, PIC or not, as on the
  // SelectionDAG path: a function's is its plabel (the descriptor a function
  // pointer is in this ABI, not its code address), anything else's the
  // address in its DLT slot.  The legalizer builds a narrow thread-local
  // variable's address; a wide one, and an offset folded into the operand,
  // are left to the SelectionDAG path.
  if (GV.isGlobal()) {
    const GlobalValue *G = GV.getGlobal();
    if (G->isThreadLocal() || GV.getOffset() != 0)
      return false;
    // Static narrow code names a global in this module by its absolute
    // address, as the SelectionDAG path does.
    if (!Wide && !TM.isPositionIndependent() && !isFunctionAddress(G) &&
        TM.shouldAssumeDSOLocal(G)) {
      Register Hi = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
      auto IHi = MIB.buildInstr(PARISC::LDIL, {Hi}, {})
                     .addGlobalAddress(G, 0, PARISCMO::MO_HI);
      constrainSelectedInstRegOperands(*IHi, TII, TRI, RBI);
      auto ILo = MIB.buildInstr(PARISC::LDO, {MI.getOperand(0).getReg()}, {Hi})
                     .addGlobalAddress(G, 0, PARISCMO::MO_LO);
      constrainSelectedInstRegOperands(*ILo, TII, TRI, RBI);
      MI.eraseFromParent();
      return true;
    }
    unsigned Opc =
        isFunctionAddress(G)
            ? (Wide ? PARISC::LOAD_FUNC_PLABEL64 : PARISC::LOAD_FUNC_PLABEL)
            : (Wide ? PARISC::LOAD_DATA_GOT64 : PARISC::LOAD_DATA_GOT);
    auto I = MIB.buildInstr(Opc, {MI.getOperand(0).getReg()}, {})
                 .addGlobalAddress(G);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    MI.eraseFromParent();
    return true;
  }

  // A jump table's or a block's address is local, so it takes the absolute
  // form, with the table's index or the block address in place of a symbol.
  // Position-independent code takes it from the linkage table instead, as the
  // SelectionDAG path does.
  auto AddAddr = [&](MachineInstrBuilder &I, unsigned Flag) {
    if (GV.isJTI())
      I.addJumpTableIndex(GV.getIndex(), Flag);
    else
      I.addBlockAddress(GV.getBlockAddress(), GV.getOffset(), Flag);
  };
  if (TM.isPositionIndependent()) {
    if (!GV.isJTI() && GV.getOffset() != 0)
      return false;
    auto I =
        MIB.buildInstr(Wide ? PARISC::LOAD_DATA_GOT64 : PARISC::LOAD_DATA_GOT,
                       {MI.getOperand(0).getReg()}, {});
    AddAddr(I, 0);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    MI.eraseFromParent();
    return true;
  }
  MachineRegisterInfo &RegInfo = MRI;
  const TargetRegisterClass &RC =
      Wide ? PARISC::GPRC64RegClass : PARISC::GPRCRegClass;
  Register Hi = RegInfo.createVirtualRegister(&RC);

  auto IHi = MIB.buildInstr(Wide ? PARISC::LDIL64 : PARISC::LDIL, {Hi}, {});
  AddAddr(IHi, PARISCMO::MO_HI);
  constrainSelectedInstRegOperands(*IHi, TII, TRI, RBI);
  auto ILo = MIB.buildInstr(Wide ? PARISC::LDO64 : PARISC::LDO,
                            {MI.getOperand(0).getReg()}, {Hi});
  AddAddr(ILo, PARISCMO::MO_LO);
  constrainSelectedInstRegOperands(*ILo, TII, TRI, RBI);
  MI.eraseFromParent();
  return true;
}

Register
PARISCInstructionSelector::zeroAsR0(Register Reg,
                                    const MachineRegisterInfo &MRI) const {
  std::optional<int64_t> C = getIConstantVRegSExtVal(Reg, MRI);
  return C && *C == 0 ? Register(PARISC::R0) : Reg;
}

unsigned
PARISCInstructionSelector::foldCondition(Register Cond,
                                         const MachineRegisterInfo &MRI,
                                         Register &LHS, Register &RHS) const {
  const bool Wide = STI.isWide();
  const MachineInstr *Def = MRI.getVRegDef(Cond);
  if (Def && Def->getOpcode() == TargetOpcode::G_ICMP) {
    auto Pred =
        static_cast<CmpInst::Predicate>(Def->getOperand(1).getPredicate());
    bool Swap = false;
    if (unsigned Comb = combForPredicate(Pred, Wide, Swap)) {
      LHS = zeroAsR0(Def->getOperand(2).getReg(), MRI);
      RHS = zeroAsR0(Def->getOperand(3).getReg(), MRI);
      if (Swap)
        std::swap(LHS, RHS);
      return Comb;
    }
  }
  LHS = Cond;
  RHS = PARISC::R0;
  return Wide ? PARISC::CMPB_D_NE : PARISC::COMB_NE;
}

Register PARISCInstructionSelector::wordOf(MachineIRBuilder &MIB,
                                           Register Reg) const {
  if (!Reg.isVirtual())
    return Reg;
  MachineRegisterInfo &MRI = *MIB.getMRI();
  if (MRI.getType(Reg) == LLT::scalar(32)) {
    RBI.constrainGenericRegister(Reg, PARISC::GPRCRegClass, MRI);
    return Reg;
  }
  RBI.constrainGenericRegister(Reg, PARISC::GPRC64RegClass, MRI);
  Register W = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
  MIB.buildCopy(W, Reg);
  return W;
}

bool PARISCInstructionSelector::selectICmp(MachineInstr &MI,
                                           MachineRegisterInfo &MRI) const {
  auto Pred = static_cast<CmpInst::Predicate>(MI.getOperand(1).getPredicate());
  bool Swap = false;
  const bool Wide = STI.isWide();
  unsigned Comb = combForPredicate(Pred, Wide, Swap);
  if (!Comb)
    return false;

  MachineIRBuilder MIB(MI);
  Register LHS = zeroAsR0(MI.getOperand(2).getReg(), MRI);
  Register RHS = zeroAsR0(MI.getOperand(3).getReg(), MRI);
  if (Swap)
    std::swap(LHS, RHS);
  unsigned Opc = Wide ? PARISC::PARISC_SELECT_D : PARISC::PARISC_SELECT;
  if (unsigned Narrow = Wide ? narrowCompareBranch(Comb, LHS, RHS, MRI) : 0) {
    Opc = PARISC::PARISC_SELECT_DW;
    Comb = Narrow;
    LHS = wordOf(MIB, LHS);
    RHS = wordOf(MIB, RHS);
  }

  // There is no set-on-condition; the answer is chosen by a branch, which is
  // what the select pseudo expands to.
  Register One = materializeConstant(MIB, 1);
  Register Zero = materializeConstant(MIB, 0);
  auto I =
      MIB.buildInstr(Opc, {MI.getOperand(0).getReg()}, {LHS, RHS, One, Zero})
          .addImm(Comb);
  constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectSelect(MachineInstr &MI,
                                             MachineRegisterInfo &MRI) const {
  // The condition is a value, not a flag: pick by the comparison that made it,
  // or else by comparing it against zero.  Values in floating-point registers
  // are chosen by the pseudos that keep them there; those compare 32-bit
  // general registers only, which is enough wide too for a zero-extended
  // boolean or a comparison of low words, but not for a doubleword one.
  Register Dst = MI.getOperand(0).getReg();
  Register Cond = MI.getOperand(1).getReg();
  const bool Wide = STI.isWide();
  unsigned Opc = Wide ? PARISC::PARISC_SELECT_D : PARISC::PARISC_SELECT;
  Register LHS, RHS;
  unsigned Comb = foldCondition(Cond, MRI, LHS, RHS);
  unsigned Narrow = Wide ? narrowCompareBranch(Comb, LHS, RHS, MRI) : 0;
  if (RBI.getRegBank(Dst, MRI, TRI)->getID() == PARISC::FPRRegBankID) {
    Opc = MRI.getType(Dst).getSizeInBits() == 64 ? PARISC::PARISC_SELECT_F64
                                                 : PARISC::PARISC_SELECT_F32;
    if (Wide && !Narrow) {
      LHS = Cond;
      RHS = PARISC::R0;
      Comb = PARISC::COMB_NE;
    }
  } else if (Narrow) {
    Opc = PARISC::PARISC_SELECT_DW;
  }
  MachineIRBuilder MIB(MI);
  if (Narrow) {
    Comb = Narrow;
    LHS = wordOf(MIB, LHS);
    RHS = wordOf(MIB, RHS);
  }
  auto I = MIB.buildInstr(Opc, {Dst},
                          {LHS, RHS, MI.getOperand(2).getReg(),
                           MI.getOperand(3).getReg()})
               .addImm(Comb);
  constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  MI.eraseFromParent();
  return true;
}

bool PARISCInstructionSelector::selectBrCond(MachineInstr &MI,
                                             MachineRegisterInfo &MRI) const {
  // Branch on the comparison that made the condition, or else when the
  // condition is not zero.
  Register LHS, RHS;
  unsigned Comb = foldCondition(MI.getOperand(0).getReg(), MRI, LHS, RHS);
  MachineIRBuilder MIB(MI);
  MachineBasicBlock *Dest = MI.getOperand(1).getMBB();
  unsigned Narrow = 0;
  if (STI.isWide() && (Narrow = narrowCompareBranch(Comb, LHS, RHS, MRI)))
    Comb = Narrow;

  // A five-bit constant other than zero is cmpib's immediate, which comes
  // first; 16 and -17 may reach it by a change of condition.  Narrowed, only
  // the low word of a constant is compared.
  auto ImmOperand = [&](Register R) -> std::optional<int64_t> {
    if (!R.isVirtual())
      return std::nullopt;
    std::optional<int64_t> C = getIConstantVRegSExtVal(R, MRI);
    if (C && Narrow)
      C = SignExtend64<32>(*C);
    if (C && *C != 0 && *C >= -17 && *C <= 16)
      return C;
    return std::nullopt;
  };
  // Narrowed, a doubleword register is read as its low word.
  auto Word = [&](Register R) { return Narrow ? wordOf(MIB, R) : R; };
  unsigned ImmOpc = 0;
  std::optional<int64_t> Imm;
  Register Reg;
  if ((Imm = ImmOperand(LHS)) &&
      (ImmOpc = PARISC::getCompareImmBranch(Comb, *Imm))) {
    Reg = RHS;
  } else if ((Imm = ImmOperand(RHS)) &&
             (ImmOpc = PARISC::getCompareImmBranch(
                  PARISC::getSwappedCompareBranch(Comb), *Imm))) {
    Reg = LHS;
  }
  if (ImmOpc) {
    Reg = Word(Reg);
    auto I =
        MIB.buildInstr(ImmOpc).addImm(*Imm).addReg(Reg).addMBB(Dest).addImm(0);
    constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    MI.eraseFromParent();
    return true;
  }

  LHS = Word(LHS);
  RHS = Word(RHS);
  auto I = MIB.buildInstr(Comb).addReg(LHS).addReg(RHS).addMBB(Dest);
  constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  MI.eraseFromParent();
  return true;
}

// The carry is the PSW's C bit, which every add and subtract writes, and a
// subtraction's C bit is the complement of its borrow.  When the instruction
// consuming it comes straight after the one producing it, and nothing else
// wants it, it passes through the bit; otherwise it is kept in a register as 0
// or 1 and put back in the bit just before it is used.  The bit is not a
// virtual register, so the consumer reads the producer's sum as well: a
// producer whose sum nothing read would be erased as dead before it was
// selected, taking the carry with it.
bool PARISCInstructionSelector::selectCarryOp(MachineInstr &MI,
                                              MachineRegisterInfo &MRI) const {
  if (STI.isWide())
    return false;
  unsigned Opc = MI.getOpcode();
  bool IsAdd = Opc == TargetOpcode::G_UADDO || Opc == TargetOpcode::G_UADDE;
  bool HasIn = Opc == TargetOpcode::G_UADDE || Opc == TargetOpcode::G_USUBE;
  Register Res = MI.getOperand(0).getReg();
  Register CarryOut = MI.getOperand(1).getReg();
  Register LHS = MI.getOperand(2).getReg();
  Register RHS = MI.getOperand(3).getReg();
  MachineIRBuilder MIB(MI);

  unsigned NewOpc = IsAdd ? PARISC::ADDCC : PARISC::SUBCC;
  Register KeepAlive;
  if (HasIn) {
    Register CarryIn = MI.getOperand(4).getReg();
    const MachineInstr *Def = MRI.getVRegDef(CarryIn);
    const MachineInstr *Prev = MI.getPrevNode();
    while (Prev && Prev->isDebugInstr())
      Prev = Prev->getPrevNode();
    unsigned DefOpc = Def ? Def->getOpcode() : 0;
    bool Direct = Def == Prev && MRI.hasOneNonDBGUse(CarryIn) &&
                  (IsAdd ? DefOpc == TargetOpcode::G_UADDO ||
                               DefOpc == TargetOpcode::G_UADDE
                         : DefOpc == TargetOpcode::G_USUBO ||
                               DefOpc == TargetOpcode::G_USUBE);
    if (!Direct) {
      // Only bit 0 of an s1 is defined, unless it came out of a carry or a
      // compare, which write 0 or 1.
      bool IsBool =
          DefOpc == TargetOpcode::G_UADDO || DefOpc == TargetOpcode::G_UADDE ||
          DefOpc == TargetOpcode::G_USUBO || DefOpc == TargetOpcode::G_USUBE ||
          DefOpc == TargetOpcode::G_ICMP;
      if (!IsBool) {
        Register Bit = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
        auto I = MIB.buildInstr(PARISC::EXTRU, {Bit}, {CarryIn})
                     .addImm(31)
                     .addImm(1);
        constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
        CarryIn = Bit;
      }
      // c + -1 carries exactly when c is 1, and 0 - b borrows exactly when b
      // is 1.
      Register Scratch = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
      auto I =
          MIB.buildInstr(IsAdd ? PARISC::ADDI : PARISC::SUBI, {Scratch}, {})
              .addImm(IsAdd ? -1 : 0)
              .addUse(CarryIn);
      constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
    }
    NewOpc = IsAdd ? PARISC::ADDWC : PARISC::SUBB;
    if (Direct)
      KeepAlive = Def->getOperand(0).getReg();
  }
  auto I = MIB.buildInstr(NewOpc, {Res}, {LHS, RHS});
  if (KeepAlive)
    I.addReg(KeepAlive, RegState::Implicit);
  constrainSelectedInstRegOperands(*I, TII, TRI, RBI);

  if (!MRI.use_nodbg_empty(CarryOut)) {
    // addc %r0, %r0 reads the C bit out; a borrow is one minus it.
    Register C =
        IsAdd ? CarryOut : MRI.createVirtualRegister(&PARISC::GPRCRegClass);
    auto Read = MIB.buildInstr(PARISC::ADDWC, {C}, {})
                    .addReg(PARISC::R0)
                    .addReg(PARISC::R0);
    constrainSelectedInstRegOperands(*Read, TII, TRI, RBI);
    if (!IsAdd) {
      auto Not =
          MIB.buildInstr(PARISC::SUBI, {CarryOut}, {}).addImm(1).addUse(C);
      constrainSelectedInstRegOperands(*Not, TII, TRI, RBI);
    }
  }
  MI.eraseFromParent();
  return true;
}

// The fcmp condition for a predicate, single and double.  Each condition
// includes or excludes unordered on its own, except that there is no unordered
// or equal, nor its opposite ordered and not equal, so those two are the
// complements of <> and = respectively.
static std::pair<unsigned, unsigned> fcmpForPredicate(CmpInst::Predicate Pred,
                                                      bool &Invert) {
  Invert = false;
  switch (Pred) {
  case CmpInst::FCMP_UNE:
    Invert = true;
    [[fallthrough]];
  case CmpInst::FCMP_OEQ:
    return {PARISC::FCMP_EQ_SGL, PARISC::FCMP_EQ_DBL};
  case CmpInst::FCMP_UEQ:
    Invert = true;
    [[fallthrough]];
  case CmpInst::FCMP_ONE:
    return {PARISC::FCMP_NE_SGL, PARISC::FCMP_NE_DBL};
  case CmpInst::FCMP_OLT:
    return {PARISC::FCMP_LT_SGL, PARISC::FCMP_LT_DBL};
  case CmpInst::FCMP_OLE:
    return {PARISC::FCMP_LE_SGL, PARISC::FCMP_LE_DBL};
  case CmpInst::FCMP_OGT:
    return {PARISC::FCMP_GT_SGL, PARISC::FCMP_GT_DBL};
  case CmpInst::FCMP_OGE:
    return {PARISC::FCMP_GE_SGL, PARISC::FCMP_GE_DBL};
  case CmpInst::FCMP_ORD:
    return {PARISC::FCMP_ORD_SGL, PARISC::FCMP_ORD_DBL};
  case CmpInst::FCMP_UNO:
    return {PARISC::FCMP_UNO_SGL, PARISC::FCMP_UNO_DBL};
  case CmpInst::FCMP_ULE:
    return {PARISC::FCMP_NOT_GT_SGL, PARISC::FCMP_NOT_GT_DBL};
  case CmpInst::FCMP_UGE:
    return {PARISC::FCMP_NOT_LT_SGL, PARISC::FCMP_NOT_LT_DBL};
  case CmpInst::FCMP_ULT:
    return {PARISC::FCMP_NOT_GE_SGL, PARISC::FCMP_NOT_GE_DBL};
  case CmpInst::FCMP_UGT:
    return {PARISC::FCMP_NOT_LE_SGL, PARISC::FCMP_NOT_LE_DBL};
  default:
    return {0, 0};
  }
}

// The set-on-condition pseudos write 0 or 1 to a word register, which wide is
// the low half of the doubleword one.
bool PARISCInstructionSelector::selectFCmp(MachineInstr &MI,
                                           MachineRegisterInfo &MRI) const {
  auto Pred = static_cast<CmpInst::Predicate>(MI.getOperand(1).getPredicate());
  Register Dst = MI.getOperand(0).getReg();
  Register LHS = MI.getOperand(2).getReg();
  Register RHS = MI.getOperand(3).getReg();
  const TargetRegisterClass *DstRC =
      STI.isWide() ? &PARISC::GPRC64RegClass : &PARISC::GPRCRegClass;
  MachineIRBuilder MIB(MI);

  if (Pred == CmpInst::FCMP_FALSE || Pred == CmpInst::FCMP_TRUE) {
    MIB.buildCopy(Dst, materializeConstant(MIB, Pred == CmpInst::FCMP_TRUE));
    MI.eraseFromParent();
    return RBI.constrainGenericRegister(Dst, *DstRC, MRI);
  }

  bool Invert;
  auto [Sgl, Dbl] = fcmpForPredicate(Pred, Invert);
  if (!Sgl)
    return false;
  bool IsDbl = MRI.getType(LHS).getSizeInBits() == 64;
  Register Res = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
  auto I =
      MIB.buildInstr(IsDbl ? PARISC::PARISC_FSETCC64 : PARISC::PARISC_FSETCC32,
                     {Res}, {LHS, RHS})
          .addImm(IsDbl ? Dbl : Sgl);
  constrainSelectedInstRegOperands(*I, TII, TRI, RBI);
  if (Invert) {
    Register Not = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
    auto N = MIB.buildInstr(PARISC::SUBI, {Not}, {}).addImm(1).addUse(Res);
    constrainSelectedInstRegOperands(*N, TII, TRI, RBI);
    Res = Not;
  }
  MIB.buildCopy(Dst, Res);
  MI.eraseFromParent();
  return RBI.constrainGenericRegister(Dst, *DstRC, MRI);
}

void PARISCInstructionSelector::foldAddressOffset(
    MachineInstr &MI, MachineRegisterInfo &MRI) const {
  auto Fits = [&](int64_t Off) {
    switch (MI.getOpcode()) {
    case PARISC::LDW:
    case PARISC::LDH:
    case PARISC::LDB:
    case PARISC::STW:
    case PARISC::STH:
    case PARISC::STB:
    case PARISC::LDW64:
    case PARISC::LDH64:
    case PARISC::LDB64:
    case PARISC::STW64:
    case PARISC::STH64:
    case PARISC::STB64:
      return isInt<14>(Off);
    case PARISC::LDD:
    case PARISC::STD:
      return isInt<14>(Off) && Off % 8 == 0;
    // Wide, the long forms reach an aligned fourteen bits.
    case PARISC::FLDWS:
    case PARISC::FSTWS:
      return isInt<5>(Off) || (STI.isWide() && isInt<14>(Off) && Off % 4 == 0);
    case PARISC::FLDDS:
    case PARISC::FSTDS:
      return isInt<5>(Off) || (STI.isWide() && isInt<14>(Off) && Off % 8 == 0);
    default:
      return false;
    }
  };
  // The long form, where the short one's five bits do not reach.
  auto SetForm = [&](int64_t Off) {
    if (isInt<5>(Off))
      return;
    switch (MI.getOpcode()) {
    case PARISC::FLDWS:
      MI.setDesc(TII.get(PARISC::FLDW));
      break;
    case PARISC::FSTWS:
      MI.setDesc(TII.get(PARISC::FSTW));
      break;
    case PARISC::FLDDS:
      MI.setDesc(TII.get(PARISC::FLDD));
      break;
    case PARISC::FSTDS:
      MI.setDesc(TII.get(PARISC::FSTD));
      break;
    }
  };
  // Every one of these has its base at operand 1 and its displacement at 2.
  if (!Fits(0) || !MI.getOperand(2).isImm() || MI.getOperand(2).getImm() != 0)
    return;
  Register Addr = MI.getOperand(1).getReg();
  // The floating-point forms take the address through a copy into GPRC.
  MachineInstr *Copy = MRI.getVRegDef(Addr);
  if (Copy && Copy->isCopy() && Copy->getOperand(1).getReg().isVirtual() &&
      MRI.hasOneNonDBGUse(Addr))
    Addr = Copy->getOperand(1).getReg();
  else
    Copy = nullptr;
  // Look through a chain of constant adds, as legalization leaves when it
  // splits an access that already had an offset.  The adds are left for
  // InstructionSelect to erase once nothing uses them.
  Register Base = Addr;
  int64_t Off = 0;
  for (MachineInstr *Add = MRI.getVRegDef(Addr);
       Add && Add->getOpcode() == TargetOpcode::G_PTR_ADD;
       Add = MRI.getVRegDef(Add->getOperand(1).getReg())) {
    std::optional<int64_t> C =
        getIConstantVRegSExtVal(Add->getOperand(2).getReg(), MRI);
    if (!C || !Fits(Off + *C))
      break;
    Off += *C;
    Base = Add->getOperand(1).getReg();
  }
  // A frame address goes straight into an integer access, for
  // eliminateFrameIndex to rewrite, and the ldo that would compute it is erased
  // once unused.  A narrow floating-point access reaches only five bits, which
  // a stack slot is rarely within, and it would then need an ldo of its own,
  // where one register holding the address serves every access to the slot.
  // The exception is a narrow transfer slot, which is likely to end up at
  // -16(%sp).  Wide, eliminateFrameIndex picks the long form.
  MachineInstr *Def = MRI.getVRegDef(Base);
  bool IsFP =
      MI.getOpcode() == PARISC::FLDWS || MI.getOpcode() == PARISC::FLDDS ||
      MI.getOpcode() == PARISC::FSTWS || MI.getOpcode() == PARISC::FSTDS;
  if (Def && Def->getOpcode() == TargetOpcode::G_FRAME_INDEX &&
      (!IsFP || STI.isWide() ||
       MI.getMF()->getInfo<PARISCMachineFunctionInfo>()->isTransferFI(
           Def->getOperand(1).getIndex()))) {
    MI.getOperand(1).ChangeToFrameIndex(Def->getOperand(1).getIndex());
    MI.getOperand(2).setImm(Off);
    return;
  }
  if (Base == Addr) {
    foldAddressIndex(MI, Addr, Copy, MRI);
    return;
  }
  if (Copy)
    Copy->getOperand(1).setReg(Base);
  else
    MI.getOperand(1).setReg(Base);
  MI.getOperand(2).setImm(Off);
  if (IsFP)
    SetForm(Off);
  RBI.constrainGenericRegister(
      Base, STI.isWide() ? PARISC::GPRC64RegClass : PARISC::GPRCRegClass, MRI);
}

// A load from the sum of two registers is an indexed load, scaled when the
// index is shifted by the access size, as the SelectionDAG's addrx patterns
// select it.  A sum something else uses stays one, as there.
void PARISCInstructionSelector::foldAddressIndex(
    MachineInstr &MI, Register Addr, MachineInstr *Copy,
    MachineRegisterInfo &MRI) const {
  unsigned Opc, ScaledOpc, Shift;
  bool IsFP = false;
  switch (MI.getOpcode()) {
  case PARISC::LDD:
    Opc = PARISC::LDDX, ScaledOpc = PARISC::LDDX_S, Shift = 3;
    break;
  case PARISC::LDW64:
    Opc = PARISC::LDWX64, ScaledOpc = PARISC::LDWX64_S, Shift = 2;
    break;
  case PARISC::LDH64:
    Opc = PARISC::LDHX64, ScaledOpc = PARISC::LDHX64_S, Shift = 1;
    break;
  case PARISC::LDB64:
    Opc = PARISC::LDBX64, ScaledOpc = PARISC::LDBX64, Shift = 0;
    break;
  case PARISC::LDW:
    Opc = PARISC::LDWX, ScaledOpc = PARISC::LDWX_S, Shift = 2;
    break;
  case PARISC::LDH:
    Opc = PARISC::LDHX, ScaledOpc = PARISC::LDHX_S, Shift = 1;
    break;
  case PARISC::LDB:
    Opc = PARISC::LDBX, ScaledOpc = PARISC::LDBX, Shift = 0;
    break;
  case PARISC::FLDWS:
    Opc = PARISC::FLDWX, ScaledOpc = PARISC::FLDWX_S, Shift = 2, IsFP = true;
    break;
  case PARISC::FLDDS:
    Opc = PARISC::FLDDX, ScaledOpc = PARISC::FLDDX_S, Shift = 3, IsFP = true;
    break;
  default:
    return;
  }
  MachineInstr *Add = MRI.getVRegDef(Addr);
  if (!Add || Add->getOpcode() != TargetOpcode::G_PTR_ADD ||
      !MRI.hasOneNonDBGUse(Addr))
    return;
  Register Base = Add->getOperand(1).getReg();
  Register Index = Add->getOperand(2).getReg();
  if (getIConstantVRegValWithLookThrough(Index, MRI))
    return;
  MachineInstr *Shl = MRI.getVRegDef(Index);
  if (Shift && Shl && Shl->getOpcode() == TargetOpcode::G_SHL) {
    auto Amt =
        getIConstantVRegValWithLookThrough(Shl->getOperand(2).getReg(), MRI);
    if (Amt && Amt->Value == Shift) {
      Index = Shl->getOperand(1).getReg();
      Opc = ScaledOpc;
    }
  }
  MachineIRBuilder MIB(MI);
  // Wide, the FP forms take the 64-bit registers reinterpreted as GPRC, as the
  // address copy did.
  if (IsFP && STI.isWide()) {
    Base = MIB.buildCopy(&PARISC::GPRCRegClass, Base).getReg(0);
    Index = MIB.buildCopy(&PARISC::GPRCRegClass, Index).getReg(0);
  }
  auto New = MIB.buildInstr(Opc, {MI.getOperand(0).getReg()}, {Index});
  if (IsFP)
    New.addImm(-1);
  New.addReg(Base).cloneMemRefs(MI);
  constrainSelectedInstRegOperands(*New, TII, TRI, RBI);
  MI.eraseFromParent();
  if (Copy)
    Copy->eraseFromParent();
}

bool PARISCInstructionSelector::select(MachineInstr &MI) {
  if (!MI.isPreISelOpcode()) {
    // Copies and other already-real instructions only need their operands
    // constrained, except a copy from one register file to the other.
    if (MI.isCopy()) {
      if (isFPR(MI.getOperand(0).getReg()) != isFPR(MI.getOperand(1).getReg()))
        return selectCopyAcrossFiles(MI, MI.getMF()->getRegInfo());
      return constrainGenericOperands(MI);
    }
    return true;
  }

  MachineRegisterInfo &MRI = MI.getParent()->getParent()->getRegInfo();

  // The imported load and store patterns match integers only.  A loaded
  // pointer's users have all been selected by now, so its type can simply
  // change; a stored pointer's def may not have been, so it gets a copy.
  LLT SNat = LLT::scalar(STI.isWide() ? 64 : 32);
  if (MI.getOpcode() == TargetOpcode::G_LOAD &&
      MRI.getType(MI.getOperand(0).getReg()).isPointer())
    MRI.setType(MI.getOperand(0).getReg(), SNat);
  if (MI.getOpcode() == TargetOpcode::G_STORE &&
      MRI.getType(MI.getOperand(0).getReg()).isPointer()) {
    MachineIRBuilder MIB(MI);
    Register Val = MIB.buildCopy(SNat, MI.getOperand(0)).getReg(0);
    MI.getOperand(0).setReg(Val);
    RBI.constrainGenericRegister(
        Val, STI.isWide() ? PARISC::GPRC64RegClass : PARISC::GPRCRegClass, MRI);
  }

  // Nothing reorders or folds an instruction from here on, so a strict
  // operation is the ordinary one, as the other path makes it.
  switch (MI.getOpcode()) {
  case TargetOpcode::G_STRICT_FADD:
    MI.setDesc(TII.get(TargetOpcode::G_FADD));
    break;
  case TargetOpcode::G_STRICT_FSUB:
    MI.setDesc(TII.get(TargetOpcode::G_FSUB));
    break;
  case TargetOpcode::G_STRICT_FMUL:
    MI.setDesc(TII.get(TargetOpcode::G_FMUL));
    break;
  case TargetOpcode::G_STRICT_FDIV:
    MI.setDesc(TII.get(TargetOpcode::G_FDIV));
    break;
  default:
    break;
  }

  // The imported patterns only ever address a register, since G_PTR_ADD is not
  // the add they are written with; fold the displacement into what they chose.
  unsigned Opc = MI.getOpcode();
  if (Opc == TargetOpcode::G_LOAD || Opc == TargetOpcode::G_STORE ||
      Opc == TargetOpcode::G_ZEXTLOAD || Opc == TargetOpcode::G_SEXTLOAD) {
    MachineBasicBlock &MBB = *MI.getParent();
    MachineInstr *Prev = MI.getPrevNode();
    MachineInstr *Next = MI.getNextNode();
    // An atomic load is a plain one, which the fences around it order, but the
    // imported patterns refuse an atomic memory operand; they see a plain copy
    // of it, and what they chose gets the original back.
    MachineMemOperand *MMO = *MI.memoperands_begin();
    bool Atomic = MMO->isAtomic();
    if (Atomic) {
      MachineFunction &MF = *MBB.getParent();
      MI.setMemRefs(MF, {MF.getMachineMemOperand(
                            MMO->getPointerInfo(), MMO->getFlags(),
                            MMO->getMemoryType(), MMO->getBaseAlign())});
    }
    if (!selectImpl(MI, *CoverageInfo))
      return false;
    // Folding may replace an instruction, so gather them first.
    SmallVector<MachineInstr *, 4> NewMIs;
    for (MachineInstr &New :
         make_range(Prev ? std::next(Prev->getIterator()) : MBB.begin(),
                    Next ? Next->getIterator() : MBB.end()))
      NewMIs.push_back(&New);
    for (MachineInstr *New : NewMIs) {
      if (Atomic && New->mayLoad())
        New->setMemRefs(*MBB.getParent(), {MMO});
      foldAddressOffset(*New, MRI);
    }
    return true;
  }

  if (selectImpl(MI, *CoverageInfo))
    return true;

  bool Selected = false;
  switch (MI.getOpcode()) {
  case TargetOpcode::G_CONSTANT:
    Selected = selectConstant(MI, MRI);
    break;
  case TargetOpcode::G_FRAME_INDEX:
    Selected = selectFrameIndex(MI, MRI);
    break;
  case TargetOpcode::G_MERGE_VALUES:
  case TargetOpcode::G_UNMERGE_VALUES:
    Selected = selectWords(MI, MRI);
    break;
  case TargetOpcode::G_PTR_ADD:
    Selected = selectPtrAdd(MI, MRI);
    break;
  case TargetOpcode::G_DYN_STACKALLOC:
    Selected = selectDynStackAlloc(MI, MRI);
    break;
  case TargetOpcode::G_ICMP:
    Selected = selectICmp(MI, MRI);
    break;
  case TargetOpcode::G_SELECT:
    Selected = selectSelect(MI, MRI);
    break;
  case TargetOpcode::G_BRCOND:
    Selected = selectBrCond(MI, MRI);
    break;
  case TargetOpcode::G_SEXT:
  case TargetOpcode::G_ZEXT:
  case TargetOpcode::G_ANYEXT:
    Selected = selectExt(MI, MRI);
    break;
  case TargetOpcode::G_SHL:
  case TargetOpcode::G_LSHR:
  case TargetOpcode::G_ASHR:
    Selected = selectShift(MI, MRI);
    break;
  case TargetOpcode::G_FSHR:
    Selected = selectFunnelShift(MI, MRI);
    break;
  case TargetOpcode::G_GLOBAL_VALUE:
  case TargetOpcode::G_JUMP_TABLE:
  case TargetOpcode::G_BLOCK_ADDR:
    Selected = selectGlobalValue(MI, MRI);
    break;
  case TargetOpcode::G_FCMP:
    Selected = selectFCmp(MI, MRI);
    break;
  case TargetOpcode::G_UADDO:
  case TargetOpcode::G_UADDE:
  case TargetOpcode::G_USUBO:
  case TargetOpcode::G_USUBE:
    Selected = selectCarryOp(MI, MRI);
    break;
  case TargetOpcode::G_TRUNC:
    // Narrow, a doubleword in the general registers is a pair, and its low
    // bits are the low word's register; a plain copy would read the pair.
    if (!STI.isWide() &&
        MRI.getType(MI.getOperand(1).getReg()).getSizeInBits() == 64 &&
        !isFPR(MI.getOperand(1).getReg())) {
      if (!RBI.constrainGenericRegister(MI.getOperand(1).getReg(),
                                        PARISC::GR64RegClass, MRI) ||
          !RBI.constrainGenericRegister(MI.getOperand(0).getReg(),
                                        PARISC::GPRCRegClass, MRI))
        return false;
      MI.setDesc(TII.get(TargetOpcode::COPY));
      MI.getOperand(1).setSubReg(sub_lo);
      return true;
    }
    [[fallthrough]];
  case TargetOpcode::G_INTTOPTR:
  case TargetOpcode::G_PTRTOINT:
    // A narrower value lives in the low bits of the same register, and a
    // pointer is just an address held in one, so none of these move anything.
    MI.setDesc(TII.get(TargetOpcode::COPY));
    Selected = constrainGenericOperands(MI);
    break;
  case TargetOpcode::G_BR:
    MI.setDesc(TII.get(PARISC::BRANCH));
    Selected = true;
    break;
  case TargetOpcode::G_FENCE:
    // As the SelectionDAG path selects ATOMIC_FENCE.
    BuildMI(*MI.getParent(), MI, MI.getDebugLoc(),
            TII.get(MI.getOperand(1).getImm() == SyncScope::SingleThread
                        ? TargetOpcode::MEMBARRIER
                        : PARISC::PARISC_FENCE));
    MI.eraseFromParent();
    return true;
  case TargetOpcode::G_BRINDIRECT: {
    // bv,n %r0(target), as the SelectionDAG path selects BRIND.  bv names a
    // word register; a wide target is a doubleword one, the same register in
    // the other class, so it is copied across rather than constrained, which
    // would clash with the class its definition is selected to.
    if (STI.isWide()) {
      Register Target = MI.getOperand(0).getReg();
      Register Word = MRI.createVirtualRegister(&PARISC::GPRCRegClass);
      BuildMI(*MI.getParent(), MI, MI.getDebugLoc(),
              TII.get(TargetOpcode::COPY), Word)
          .addReg(Target);
      if (!RBI.constrainGenericRegister(Target, PARISC::GPRC64RegClass, MRI))
        return false;
      MI.getOperand(0).setReg(Word);
    }
    MI.setDesc(TII.get(PARISC::BV));
    constrainSelectedInstRegOperands(MI, TII, TRI, RBI);
    Selected = true;
    break;
  }
  case TargetOpcode::G_PHI: {
    // RegBankSelect maps a phi as a copy, by its result alone, and never
    // repairs an incoming value in the other file.  Eliminating the phi would
    // then need a move between the files, which does not exist, so the value
    // crosses through memory at the end of its block.
    Register Dst = MI.getOperand(0).getReg();
    for (unsigned I = 1, E = MI.getNumOperands(); I < E; I += 2) {
      MachineOperand &In = MI.getOperand(I);
      if (isFPR(In.getReg()) == isFPR(Dst))
        continue;
      MachineBasicBlock &Pred = *MI.getOperand(I + 1).getMBB();
      Register Crossed = MRI.cloneVirtualRegister(Dst);
      MachineInstr *Copy =
          BuildMI(Pred, Pred.getFirstTerminator(), MI.getDebugLoc(),
                  TII.get(TargetOpcode::COPY), Crossed)
              .addReg(In.getReg());
      if (!selectCopyAcrossFiles(*Copy, MRI))
        return false;
      In.setReg(Crossed);
    }
    MI.setDesc(TII.get(TargetOpcode::PHI));
    Selected = constrainGenericOperands(MI);
    break;
  }
  case TargetOpcode::G_IMPLICIT_DEF:
    MI.setDesc(TII.get(TargetOpcode::IMPLICIT_DEF));
    Selected = constrainGenericOperands(MI);
    break;
  case TargetOpcode::G_FREEZE:
    // Nothing is undefined in a register: a freeze is a copy, and its
    // operands share a bank.
    MI.setDesc(TII.get(TargetOpcode::COPY));
    Selected = constrainGenericOperands(MI);
    break;
  default:
    break;
  }
  if (Selected)
    return true;

  LLVM_DEBUG(dbgs() << "Failed to select: " << MI);
  return false;
}

namespace llvm {
InstructionSelector *
createPARISCInstructionSelector(const PARISCTargetMachine &TM,
                                const PARISCSubtarget &STI,
                                const PARISCRegisterBankInfo &RBI) {
  return new PARISCInstructionSelector(TM, STI, RBI);
}
} // end namespace llvm
