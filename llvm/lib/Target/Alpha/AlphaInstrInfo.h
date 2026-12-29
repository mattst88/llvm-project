//===-- AlphaInstrInfo.h - Alpha Instruction Information --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Alpha implementation of the TargetInstrInfo class.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_ALPHAINSTRINFO_H
#define LLVM_LIB_TARGET_ALPHA_ALPHAINSTRINFO_H

#include "AlphaRegisterInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#define GET_INSTRINFO_HEADER
#include "AlphaGenInstrInfo.inc"

namespace llvm {

class AlphaSubtarget;

// The words of a __builtin_setjmp buffer, laid out as gcc has them.
namespace AlphaSjLj {
enum : int64_t { FPOffset = 0, ResumeOffset = 8, SPOffset = 16 };
} // namespace AlphaSjLj

// Give an instruction built out of MI's expansion the memory operands MI
// carried, narrowed to the half of the access it performs.  A read-modify-write
// pseudo claims both a load and a store; the verifier rejects a load handed an
// operand that claims a store, and the other way round.
void addNarrowedMemOperands(MachineInstrBuilder MIB, const MachineInstr &MI,
                            MachineMemOperand::Flags Half);

class AlphaInstrInfo : public AlphaGenInstrInfo {
  const AlphaRegisterInfo RI;

  // An estimate of the module's text size, and the module it was taken from.
  // The outliner asks for it once per candidate and the answer cannot change
  // while it runs, so it is computed on the first ask and kept; a
  // TargetMachine, and so an AlphaInstrInfo, handles one module.
  mutable const Module *TextSizeModule = nullptr;
  mutable uint64_t TextSizeEstimate = 0;

  uint64_t getModuleTextSizeEstimate(
      const Module &M,
      function_ref<MachineFunction *(const Function &)> GetMF) const;

public:
  explicit AlphaInstrInfo(const AlphaSubtarget &STI);

  const AlphaRegisterInfo &getRegisterInfo() const { return RI; }

  void copyPhysReg(MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
                   const DebugLoc &DL, Register DestReg, Register SrcReg,
                   bool KillSrc, bool RenamableDest = false,
                   bool RenamableSrc = false) const override;

  void storeRegToStackSlot(
      MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI, Register SrcReg,
      bool isKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
      MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  void loadRegFromStackSlot(
      MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI,
      Register DestReg, int FrameIndex, const TargetRegisterClass *RC,
      Register VReg, unsigned SubReg = 0,
      MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  Register isLoadFromStackSlot(const MachineInstr &MI,
                               int &FrameIndex) const override;
  Register isLoadFromStackSlot(const MachineInstr &MI, int &FrameIndex,
                               TypeSize &MemBytes) const override;
  Register isStoreToStackSlot(const MachineInstr &MI,
                              int &FrameIndex) const override;
  Register isStoreToStackSlot(const MachineInstr &MI, int &FrameIndex,
                              TypeSize &MemBytes) const override;

  // Branch analysis.  Cond is { branch opcode, tested register }.
  bool analyzeBranch(MachineBasicBlock &MBB, MachineBasicBlock *&TBB,
                     MachineBasicBlock *&FBB,
                     SmallVectorImpl<MachineOperand> &Cond,
                     bool AllowModify) const override;

  unsigned removeBranch(MachineBasicBlock &MBB,
                        int *BytesRemoved = nullptr) const override;

  unsigned insertBranch(MachineBasicBlock &MBB, MachineBasicBlock *TBB,
                        MachineBasicBlock *FBB, ArrayRef<MachineOperand> Cond,
                        const DebugLoc &DL,
                        int *BytesAdded = nullptr) const override;

  bool
  reverseBranchCondition(SmallVectorImpl<MachineOperand> &Cond) const override;

  // A !gprelhigh ldah of a constant-pool entry reads $29, which is not a
  // constant register, but holds this function's global pointer wherever the
  // body reads it.
  bool isReMaterializableImpl(const MachineInstr &MI) const override;
  bool isIgnorableUse(const MachineInstr &MI, unsigned OpIdx) const override;

  // The size in bytes of an instruction; inline assembly needs its length
  // estimated so branch relaxation sees large asm blocks.
  unsigned getInstSizeInBytes(const MachineInstr &MI) const override;
  InstSizeVerifyMode
  getInstSizeVerifyMode(const MachineInstr &MI) const override;

  MCInst getNop() const override;

  unsigned getTailMergeSize(const MachineFunction &MF) const override;

  // Expands the pre-BWX byte/word store, which is held together as one
  // instruction until here so that no other update of the same quadword can be
  // scheduled between its load and its store.
  bool expandPostRAPseudo(MachineInstr &MI) const override;

  // The entry ldgp must stay the function's first instruction: its !gpdisp
  // relocation assumes the procedure value ($27) equals the ldah's address, so
  // nothing may be scheduled in front of it.
  bool isSchedulingBoundary(const MachineInstr &MI,
                            const MachineBasicBlock *MBB,
                            const MachineFunction &MF) const override;

  // Branch relaxation: the conditional and unconditional branches have a 21-bit
  // displacement (+/- 4 MiB); a target beyond that is reached with an indirect
  // jump through a materialized block address.
  MachineBasicBlock *getBranchDestBlock(const MachineInstr &MI) const override;
  bool isBranchOffsetInRange(unsigned BranchOpc,
                             int64_t BrOffset) const override;
  void insertIndirectBranch(MachineBasicBlock &MBB,
                            MachineBasicBlock &NewDestBB,
                            MachineBasicBlock &RestoreBB, const DebugLoc &DL,
                            int64_t BrOffset, RegScavenger *RS) const override;

  // Reassociate chains of these operations (via the machine combiner) to
  // shorten the critical path on the out-of-order 21264.
  bool useMachineCombiner() const override { return true; }
  bool isAssociativeAndCommutative(const MachineInstr &Inst,
                                   bool Invert) const override;

  // Machine outlining: extract repeated instruction sequences into a shared
  // function called with a PC-relative bsr.  Outline by default only from
  // functions compiled for minimum size.
  bool shouldOutlineFromFunctionByDefault(MachineFunction &MF) const override;
  bool isFunctionSafeToOutlineFrom(MachineFunction &MF,
                                   bool OutlineFromLinkOnceODRs) const override;
  std::optional<std::unique_ptr<outliner::OutlinedFunction>>
  getOutliningCandidateInfo(
      std::vector<outliner::Candidate> &RepeatedSequenceLocs,
      unsigned MinRepeats) const override;
  outliner::InstrType
  getOutliningTypeImpl(function_ref<MachineFunction *(const Function &)> GetMF,
                       MachineBasicBlock::iterator &MBBI,
                       unsigned Flags) const override;
  void buildOutlinedFrame(MachineBasicBlock &MBB, MachineFunction &MF,
                          const outliner::OutlinedFunction &OF) const override;
  MachineBasicBlock::iterator
  insertOutlinedCall(Module &M, MachineBasicBlock &MBB,
                     MachineBasicBlock::iterator &It, MachineFunction &MF,
                     outliner::Candidate &C) const override;
};

// Emit the ldah half of a displacement too wide for the 16-bit field: Scratch
// = Base + (Offset's high half), with the signed 16-bit remainder returned for
// the caller to put in the displacement of whatever it emits next.  Offset must
// fit in 32 bits, which every caller checks for itself so that it can say which
// limit was passed.
//
// A high half of 0x8000 does not fit ldah's own signed field -- a frame within
// 32KB of 2GiB reaches it -- and is emitted as two ldah of 0x4000.
int64_t emitHighDisp(MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI,
                     const DebugLoc &DL, const AlphaInstrInfo &TII,
                     Register Scratch, Register Base, int64_t Offset,
                     MachineInstr::MIFlag Flag = MachineInstr::NoFlags);

// Whether MI is a floating-point instruction the operating system may have to
// complete in software: one emitted with an /s trap qualifier, which -mieee
// gives every trapping operate and compare, or cvtst/s, which is the /s form
// under its own mnemonic.  The completion handler re-executes such an
// instruction from its input registers after the hardware has already written
// the destination, so its destination must not be one of its sources (the
// Architecture Handbook's trap shadow rules, 4.7.7.3.1).
bool hasSoftwareCompletion(const MachineInstr &MI, const AlphaSubtarget &STI);

} // end namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHAINSTRINFO_H
