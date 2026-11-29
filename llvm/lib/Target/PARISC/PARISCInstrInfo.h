//===-- PARISCInstrInfo.h - PARISC Instruction Information ------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCINSTINFO_H
#define LLVM_LIB_TARGET_PARISC_PARISCINSTINFO_H

#include "PARISCRegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#define GET_INSTRINFO_HEADER
#include "PARISCGenInstrInfo.inc"

namespace llvm {

class PARISCSubtarget;

class PARISCInstrInfo : public PARISCGenInstrInfo {
  const PARISCRegisterInfo RI;

public:
  explicit PARISCInstrInfo(const PARISCSubtarget &STI);

  const PARISCRegisterInfo &getRegisterInfo() const { return RI; }

  /// The linkage-table pseudos declare a use of %r19, which only narrow
  /// position-independent code keeps; in a narrow executable, where %r19 is
  /// allocatable, point MI's use at %dp instead.
  static void useExecutableDLTBase(MachineInstr &MI);

  void copyPhysReg(MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
                   const DebugLoc &DL, Register DestReg, Register SrcReg,
                   bool KillSrc, bool RenamableDest = false,
                   bool RenamableSrc = false) const override;

  Register isLoadFromStackSlot(const MachineInstr &MI,
                               int &FrameIndex) const override;
  Register isStoreToStackSlot(const MachineInstr &MI,
                              int &FrameIndex) const override;

  void storeRegToStackSlot(
      MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI, Register SrcReg,
      bool isKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
      MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  void loadRegFromStackSlot(
      MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI,
      Register DestReg, int FrameIndex, const TargetRegisterClass *RC,
      Register VReg, unsigned SubReg = 0,
      MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  bool analyzeBranch(MachineBasicBlock &MBB, MachineBasicBlock *&TBB,
                     MachineBasicBlock *&FBB,
                     SmallVectorImpl<MachineOperand> &Cond,
                     bool AllowModify = false) const override;

  unsigned removeBranch(MachineBasicBlock &MBB,
                        int *BytesRemoved = nullptr) const override;

  unsigned insertBranch(MachineBasicBlock &MBB, MachineBasicBlock *TBB,
                        MachineBasicBlock *FBB, ArrayRef<MachineOperand> Cond,
                        const DebugLoc &DL,
                        int *BytesAdded = nullptr) const override;

  bool
  reverseBranchCondition(SmallVectorImpl<MachineOperand> &Cond) const override;

  MCInst getNop() const override;

  // Branch relaxation support.
  unsigned getInstSizeInBytes(const MachineInstr &MI) const override;

  unsigned getTailMergeSize(const MachineFunction &MF) const override;

  bool expandPostRAPseudo(MachineInstr &MI) const override;
  bool isBranchOffsetInRange(unsigned BranchOpc,
                             int64_t BrOffset) const override;
  MachineBasicBlock *getBranchDestBlock(const MachineInstr &MI) const override;
  void insertIndirectBranch(MachineBasicBlock &MBB,
                            MachineBasicBlock &NewDestBB,
                            MachineBasicBlock &RestoreBB, const DebugLoc &DL,
                            int64_t BrOffset, RegScavenger *RS) const override;

  bool getConstValDefinedInReg(const MachineInstr &MI, const Register Reg,
                               int64_t &ImmVal) const override;
  std::optional<RegImmPair> isAddImmediate(const MachineInstr &MI,
                                           Register Reg) const override;
  std::optional<ParamLoadedValue>
  describeLoadedValue(const MachineInstr &MI, Register Reg) const override;
  bool foldImmediate(MachineInstr &UseMI, MachineInstr &DefMI, Register Reg,
                     MachineRegisterInfo *MRI) const override;

  std::pair<unsigned, unsigned>
  decomposeMachineOperandsTargetFlags(unsigned TF) const override;

protected:
  std::optional<DestSourcePair>
  isCopyInstrImpl(const MachineInstr &MI) const override;

  bool shouldHoist(const MachineInstr &MI,
                   const MachineLoop *FromLoop) const override;

public:
  ArrayRef<std::pair<unsigned, const char *>>
  getSerializableDirectMachineOperandTargetFlags() const override;
};

namespace PARISC {
/// Whether \p C, a nonzero \p Bits-bit constant, is one zdepi (depdi,z): the
/// low \p Len bits of the sign-extended 5-bit \p Im deposited with their
/// lowest at bit Bits-1-\p Pos in PA-RISC numbering.  That is a small value,
/// or one whose bits above the low four are all ones, shifted left.
bool getZdepiField(uint64_t C, unsigned Bits, int &Im, unsigned &Pos,
                   unsigned &Len);

/// Whether \p MI is followed by a delay slot: a call, a conditional branch or
/// a millicode divide.
bool hasDelaySlot(const MachineInstr &MI);

/// One of the narrow far-call pseudos PARISCFarCalls forms.
bool isFarCall(unsigned Opc);
/// Whether \p MI is a far call whose expansion ends in bve,l and a nop, a
/// slot the delay-slot filler may fill: a FAR_CALL or FAR_DYNCALL on PA2.0.
bool hasFreeFarCallSlot(const MachineInstr &MI);
/// Whether a FAR_CALL or FAR_TAIL_CALL reaches its callee relative to the
/// call, rather than through the callee's plabel: true of a function defined
/// in this module, which neither moves to another module nor needs its %r19.
bool isFarCallRelative(const MachineInstr &MI);
/// The bytes a FAR_CALL or FAR_TAIL_CALL expands to.
unsigned getFarCallSize(const MachineInstr &MI);

/// cmpib, or the selected bb: an immediate, a register, the target and the
/// nullify flag.
bool isCompareImmBranch(unsigned Opc);
/// addib, with a condition codegen forms: the operands of cmpib.
bool isAddImmBranch(unsigned Opc);

/// The compare-and-branch that tests the same condition with its operands
/// exchanged: comb,< a,b is comb,> b,a.
unsigned getSwappedCompareBranch(unsigned Opc);

/// The cmpib that compares \p Imm, a nonzero five-bit immediate, in place of
/// the first register of \p Opc, or 0 if none can.  cmpib,* has no <<= or >>,
/// so for those it adjusts \p Imm by one and tests the strict or non-strict
/// condition instead.  So it does for an \p Imm of 16 or -17, one past the
/// five bits.
unsigned getCompareImmBranch(unsigned Opc, int64_t &Imm);
} // end namespace PARISC

} // end namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_PARISCINSTINFO_H
