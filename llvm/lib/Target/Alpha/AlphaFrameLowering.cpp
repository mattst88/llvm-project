//===-- AlphaFrameLowering.cpp - Alpha Frame Lowering ---------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "AlphaFrameLowering.h"
#include "AlphaInstrInfo.h"
#include "AlphaMachineFunctionInfo.h"
#include "AlphaSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/MC/MCDwarf.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"

using namespace llvm;

AlphaFrameLowering::AlphaFrameLowering(const AlphaSubtarget &STI)
    : TargetFrameLowering(StackGrowsDown, Align(16), /*LocalAreaOffset=*/0,
                          Align(16)) {}

// Adjust the stack pointer by Amount using `lda $sp, Amount($sp)`, or, when
// Amount does not fit in the 16-bit displacement, by building it in $28 first.
static void adjustStack(MachineBasicBlock &MBB,
                        MachineBasicBlock::iterator MBBI, const DebugLoc &DL,
                        const AlphaInstrInfo &TII, int64_t Amount,
                        MachineInstr::MIFlag Flag = MachineInstr::NoFlags) {
  if (Amount == 0)
    return;
  if (isInt<16>(Amount)) {
    BuildMI(MBB, MBBI, DL, TII.get(Alpha::LDA), Alpha::R30)
        .addImm(Amount)
        .addReg(Alpha::R30)
        .setMIFlag(Flag);
    return;
  }
  if (!isInt<32>(Amount))
    reportFatalUsageError(
        "Alpha stack frame larger than 2GiB is not supported");
  // Build the amount in the $28 scratch and add it to the stack pointer.  The
  // high half is never zero here: Amount did not fit in 16 bits, so it differs
  // from its own low half.
  BuildMI(MBB, MBBI, DL, TII.get(Alpha::LDA), Alpha::R28)
      .addImm((int16_t)Amount)
      .addReg(Alpha::R31)
      .setMIFlag(Flag);
  emitHighDisp(MBB, MBBI, DL, TII, Alpha::R28, Alpha::R28, Amount, Flag);
  BuildMI(MBB, MBBI, DL, TII.get(Alpha::ADDQ), Alpha::R30)
      .addReg(Alpha::R30)
      .addReg(Alpha::R28)
      .setMIFlag(Flag);
}

// The base register a frame access should use for Offset, materializing the
// part of it that does not fit the 16-bit displacement field into the $28
// scratch and rewriting Offset to what is left.  The frame-pointer save slot
// is the one frame access that does not go through eliminateFrameIndex, so it
// has to split its own offset the way that does: a function whose frame is
// large enough -- one 40KB by-value argument is enough at -O0 -- otherwise
// emits `stq $15, 39960($30)` and the assembler rejects it.
static Register materializeFrameBase(MachineBasicBlock &MBB,
                                     MachineBasicBlock::iterator MBBI,
                                     const DebugLoc &DL,
                                     const AlphaInstrInfo &TII, Register Base,
                                     int64_t &Offset,
                                     MachineInstr::MIFlag Flag) {
  if (isInt<16>(Offset))
    return Base;
  if (!isInt<32>(Offset))
    reportFatalUsageError("Alpha frame offset does not fit in 32 bits");
  Offset = emitHighDisp(MBB, MBBI, DL, TII, Alpha::R28, Base, Offset, Flag);
  return Alpha::R28;
}

static void copyReg(MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI,
                    const DebugLoc &DL, const AlphaInstrInfo &TII, Register Dst,
                    Register Src, MachineInstr::MIFlag Flag) {
  BuildMI(MBB, MBBI, DL, TII.get(Alpha::BIS), Dst)
      .addReg(Alpha::R31)
      .addReg(Src)
      .setMIFlag(Flag);
}

// Skip past the callee-save spills the prolog/epilog inserter placed at the top
// of the entry block before this runs.  It does not flag them, so they are
// recognized by the frame indices they address; the frame index operands are
// still there, since they are replaced by a later part of the same pass.
static MachineBasicBlock::iterator
skipCSRSpills(MachineBasicBlock::iterator MBBI, MachineBasicBlock &MBB,
              const MachineFrameInfo &MFI) {
  auto IsCSRSpill = [&](const MachineInstr &MI) {
    if (!MI.mayStore())
      return false;
    for (const MachineOperand &MO : MI.operands())
      if (MO.isFI())
        for (const CalleeSavedInfo &CSI : MFI.getCalleeSavedInfo())
          if (CSI.getFrameIdx() == MO.getIndex())
            return true;
    return false;
  };
  while (MBBI != MBB.end() && IsCSRSpill(*MBBI))
    ++MBBI;
  return MBBI;
}

// The offset just below the lowest fixed object, where the next fixed spill
// slot of Size bytes can go.
static int64_t nextFixedSpillOffset(const MachineFrameInfo &MFI,
                                    unsigned Size) {
  int64_t Offset = 0;
  for (int I = MFI.getObjectIndexBegin(); I != 0; ++I)
    Offset = std::min(Offset, MFI.getObjectOffset(I));
  return alignDown(Offset - (int64_t)Size, 8);
}

bool AlphaFrameLowering::hasBP(const MachineFunction &MF) const {
  // A realigned frame addresses its locals through the stack pointer, which a
  // variable-sized allocation moves; they need a register of their own then.
  return MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF) &&
         MF.getFrameInfo().hasVarSizedObjects();
}

static bool usesPreserveNone(const Function &F) {
  return F.getCallingConv() == CallingConv::PreserveNone ||
         any_of(instructions(F), [](const Instruction &I) {
           const auto *CB = dyn_cast<CallBase>(&I);
           return CB && CB->getCallingConv() == CallingConv::PreserveNone;
         });
}

Register AlphaFrameLowering::getBaseRegister(const MachineFunction &MF) const {
  // A register the user reserved holds a value of theirs, which a register
  // variable may read in this very function, so the base pointer cannot be it.
  // Any callee-saved register will do: the prologue saves it before it is set.
  const AlphaSubtarget &STI = MF.getSubtarget<AlphaSubtarget>();
  if (!STI.isRegisterReserved(Alpha::R14))
    return Alpha::R14;
  // preserve_none passes arguments in the others, and does not preserve them.
  if (usesPreserveNone(MF.getFunction()))
    reportFatalUsageError("Alpha stack realignment with a variable-sized "
                          "allocation needs $14 in a function that is or calls "
                          "a preserve_none one, but it is reserved with "
                          "-ffixed");
  for (MCPhysReg Reg :
       {Alpha::R13, Alpha::R12, Alpha::R11, Alpha::R10, Alpha::R9})
    if (!STI.isRegisterReserved(Reg))
      return Reg;
  reportFatalUsageError("Alpha stack realignment with a variable-sized "
                        "allocation needs one of $9-$14 not reserved with "
                        "-ffixed");
}

void AlphaFrameLowering::determineCalleeSaves(MachineFunction &MF,
                                              BitVector &SavedRegs,
                                              RegScavenger *RS) const {
  TargetFrameLowering::determineCalleeSaves(MF, SavedRegs, RS);
  // When a frame pointer is needed, reserve a slot for the caller's $15, which
  // the prologue saves before repurposing $15 as the frame pointer.  In a
  // realigned frame it is a fixed slot, like the other callee-save slots; see
  // assignCalleeSavedSpillSlots.
  if (hasFP(MF)) {
    auto *FI = MF.getInfo<AlphaMachineFunctionInfo>();
    MachineFrameInfo &MFI = MF.getFrameInfo();
    if (FI->getFramePointerSaveIndex() < 0)
      FI->setFramePointerSaveIndex(
          MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF)
              ? MFI.CreateFixedSpillStackObject(8, nextFixedSpillOffset(MFI, 8))
              : MFI.CreateStackObject(8, Align(8), /*isSpillSlot=*/true));
  }
  if (hasBP(MF))
    SavedRegs.set(getBaseRegister(MF));

  // A branch's 21-bit displacement reaches +/- 4 MiB.  A function that large
  // may need branch relaxation, which materializes a far target's address gp-
  // relatively; that only works if the global pointer is established in the
  // prologue.  Relaxation runs after prologue insertion, too late to request
  // it, so ask for the global pointer here once the code approaches the branch
  // range.
  const AlphaInstrInfo &TII = *MF.getSubtarget<AlphaSubtarget>().getInstrInfo();
  uint64_t Size = 0;
  for (const MachineBasicBlock &MBB : MF) {
    for (const MachineInstr &MI : MBB)
      Size += TII.getInstSizeInBytes(MI);
    if (Size > (3u << 20))
      break;
  }
  if (Size > (3u << 20))
    MF.getInfo<AlphaMachineFunctionInfo>()->setUsesGP();
}

// A local whose alignment exceeds the ABI's 16 bytes gets it by masking the
// stack pointer down to that alignment once the frame is allocated: an offset
// PEI aligned for the object, from a stack pointer that is itself aligned, is
// an aligned address.  The mask moves the stack pointer by an amount known
// only at run time, so what has to stay at a fixed place relative to the
// canonical frame address -- the callee-save slots the unwinder reads, the
// caller's $15, incoming arguments and the varargs save area -- are all fixed
// objects addressed through $15, and everything else goes through the masked
// stack pointer, or through the base pointer ($14) when a variable-sized
// allocation moves the stack pointer again.  The fixed slots sit at the top of
// the frame and the masked frame lies below them, so the two cannot overlap.
bool AlphaFrameLowering::assignCalleeSavedSpillSlots(
    MachineFunction &MF, const TargetRegisterInfo *TRI,
    std::vector<CalleeSavedInfo> &CSI) const {
  if (!TRI->hasStackRealignment(MF))
    return false;
  MachineFrameInfo &MFI = MF.getFrameInfo();
  for (CalleeSavedInfo &CS : CSI) {
    unsigned Size =
        TRI->getSpillSize(*TRI->getMinimalPhysRegClass(CS.getReg()));
    CS.setFrameIdx(
        MFI.CreateFixedSpillStackObject(Size, nextFixedSpillOffset(MFI, Size)));
  }
  return true;
}

StackOffset
AlphaFrameLowering::getFrameIndexReference(const MachineFunction &MF, int FI,
                                           Register &FrameReg) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  if (MFI.isFixedObjectIndex(FI) ||
      !MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF))
    return TargetFrameLowering::getFrameIndexReference(MF, FI, FrameReg);
  FrameReg = hasBP(MF) ? getBaseRegister(MF) : Register(Alpha::R30);
  return StackOffset::getFixed(MFI.getObjectOffset(FI) + MFI.getStackSize() +
                               MFI.getOffsetAdjustment());
}

// Re-establish $29 at the top of every landing pad; see LDGPself in
// AlphaInstrInfo.td for why one is needed.  The reload must come before
// anything else in the block but after the label the LSDA points at, or the
// unwinder lands past it.
static void emitEHPadGPReloads(MachineFunction &MF, const AlphaInstrInfo &TII) {
  for (MachineBasicBlock &MBB : MF) {
    if (!MBB.isEHPad())
      continue;
    MachineBasicBlock::iterator I = MBB.begin(), E = MBB.end();
    while (I != E && (I->isEHLabel() || I->isCFIInstruction()))
      ++I;
    BuildMI(MBB, I, DebugLoc(), TII.get(Alpha::LDGPself));
  }
}

// Set Dst to Src rounded down to Alignment.
static void realign(MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI,
                    const DebugLoc &DL, const AlphaInstrInfo &TII, Register Dst,
                    Register Src, Align Alignment, MachineInstr::MIFlag Flag) {
  uint64_t Mask = Alignment.value() - 1;
  if (isUInt<8>(Mask)) {
    BuildMI(MBB, MBBI, DL, TII.get(Alpha::BICi), Dst)
        .addReg(Src)
        .addImm(Mask)
        .setMIFlag(Flag);
    return;
  }
  int64_t Amount = -(int64_t)(Mask + 1);
  if (!isInt<32>(Amount))
    reportFatalUsageError(
        "Alpha stack alignment larger than 2GiB is not supported");
  BuildMI(MBB, MBBI, DL, TII.get(Alpha::LDA), Alpha::R28)
      .addImm((int16_t)Amount)
      .addReg(Alpha::R31)
      .setMIFlag(Flag);
  if (!isInt<16>(Amount))
    emitHighDisp(MBB, MBBI, DL, TII, Alpha::R28, Alpha::R28, Amount, Flag);
  BuildMI(MBB, MBBI, DL, TII.get(Alpha::AND), Dst)
      .addReg(Src)
      .addReg(Alpha::R28)
      .setMIFlag(Flag);
}

// A longjmp restores only $15 and $30. Rebuild the other registers the frame
// needs where it resumes: $29, and the base pointer, which the prologue formed
// by rounding down the value it left in $15.
static void emitSjLjResumes(MachineFunction &MF, const AlphaInstrInfo &TII,
                            Register BaseReg) {
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : MBB) {
      if (MI.getOpcode() != Alpha::EH_SJLJ_RESUME)
        continue;
      MachineBasicBlock::iterator I = std::next(MI.getIterator());
      BuildMI(MBB, I, DebugLoc(), TII.get(Alpha::LDGPself));
      if (BaseReg)
        realign(MBB, I, DebugLoc(), TII, BaseReg, Alpha::R15,
                MF.getFrameInfo().getMaxAlign(), MachineInstr::NoFlags);
      break;
    }
  }
}

void AlphaFrameLowering::emitPrologue(MachineFunction &MF,
                                      MachineBasicBlock &MBB) const {
  const AlphaInstrInfo &TII = *MF.getSubtarget<AlphaSubtarget>().getInstrInfo();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  auto *AFI = MF.getInfo<AlphaMachineFunctionInfo>();
  uint64_t StackSize = MFI.getStackSize();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL;

  // Establish the global pointer from the procedure value ($27) if needed.
  // This happens under -msmall-text too: a caller reaching us with a br rather
  // than a jsr aims the branch past these two instructions (R_ALPHA_BRSGP), so
  // they cost that caller nothing, and a caller from another global-pointer
  // region -- libc calling main, or invoking a callback we handed it -- gets a
  // correct $29 only because they are here.  They are the first two
  // instructions of the function wherever shrink-wrapping put the rest of the
  // prologue: the code before it reads the global pointer too, $27 holds the
  // procedure value only on entry, and that branch skips exactly two.
  if (AFI->usesGP()) {
    MachineBasicBlock &Entry = MF.front();
    Entry.addLiveIn(Alpha::R27);
    // A function that may hand its caller a foreign gp must not look to an
    // older linker as if it had the standard gp load; see LDGPsplit and
    // hidesStdGPLoad.
    const auto &TLI = *MF.getSubtarget<AlphaSubtarget>().getTargetLowering();
    BuildMI(Entry, Entry.begin(), DL,
            TII.get(TLI.hidesStdGPLoad(MF.getFunction()) ? Alpha::LDGPsplit
                                                         : Alpha::LDGP));
    emitEHPadGPReloads(MF, TII);
    emitSjLjResumes(MF, TII, hasBP(MF) ? getBaseRegister(MF) : Register());
  }

  adjustStack(MBB, MBBI, DL, TII, -(int64_t)StackSize,
              MachineInstr::FrameSetup);

  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();

  // Insert a CFI directive at Pos, which is the position *after* the
  // instruction whose effect it describes, so an asynchronous unwind from any
  // point in the prologue observes the correct state.
  auto EmitCFI = [&](MachineBasicBlock::iterator Pos,
                     const MCCFIInstruction &Inst) {
    unsigned Idx = MF.addFrameInst(Inst);
    BuildMI(MBB, Pos, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(Idx)
        .setMIFlag(MachineInstr::FrameSetup);
  };

  if (StackSize)
    EmitCFI(MBBI, MCCFIInstruction::cfiDefCfaOffset(nullptr, StackSize));

  if (hasFP(MF)) {
    // Save the caller's $15 and set $15 to the current stack pointer, before
    // the callee-save spills rather than after them: those address their slots
    // through $15, which stays put while variable stack allocations move $30.
    // The save itself must address its slot through $30, since $15 is not the
    // frame pointer yet.
    int FPSlot = AFI->getFramePointerSaveIndex();
    int64_t FPOff = MFI.getObjectOffset(FPSlot);
    unsigned DwarfFP = TRI->getDwarfRegNum(Alpha::R15, true);
    int64_t StoreOff = FPOff + (int64_t)StackSize;
    Register StoreBase = materializeFrameBase(
        MBB, MBBI, DL, TII, Alpha::R30, StoreOff, MachineInstr::FrameSetup);
    BuildMI(MBB, MBBI, DL, TII.get(Alpha::STQ))
        .addReg(Alpha::R15)
        .addReg(StoreBase)
        .addImm(StoreOff)
        .setMIFlag(MachineInstr::FrameSetup);
    EmitCFI(MBBI, MCCFIInstruction::createOffset(nullptr, DwarfFP, FPOff));
    copyReg(MBB, MBBI, DL, TII, Alpha::R15, Alpha::R30,
            MachineInstr::FrameSetup);
    EmitCFI(MBBI, MCCFIInstruction::createDefCfaRegister(nullptr, DwarfFP));
  }

  // Describe each callee-saved register once they have all been stored.  A
  // rule that arrives late is still correct -- until it does, the unwinder
  // reads the value out of the register, which still holds it -- but one that
  // arrives early sends it to a slot that has not been written.
  MachineBasicBlock::iterator Pos = skipCSRSpills(MBBI, MBB, MFI);

  // Realign the stack pointer after the spills, which reach their fixed slots
  // through $15, so that the base pointer is saved before it is set.
  if (TRI->hasStackRealignment(MF)) {
    realign(MBB, Pos, DL, TII, Alpha::R30, Alpha::R30, MFI.getMaxAlign(),
            MachineInstr::FrameSetup);
    if (hasBP(MF))
      copyReg(MBB, Pos, DL, TII, getBaseRegister(MF), Alpha::R30,
              MachineInstr::FrameSetup);
  }
  for (const CalleeSavedInfo &CSI : MFI.getCalleeSavedInfo())
    EmitCFI(Pos, MCCFIInstruction::createOffset(
                     nullptr, TRI->getDwarfRegNum(CSI.getReg(), true),
                     MFI.getObjectOffset(CSI.getFrameIdx())));
}

void AlphaFrameLowering::emitEpilogue(MachineFunction &MF,
                                      MachineBasicBlock &MBB) const {
  const AlphaInstrInfo &TII = *MF.getSubtarget<AlphaSubtarget>().getInstrInfo();
  auto *AFI = MF.getInfo<AlphaMachineFunctionInfo>();
  uint64_t StackSize = MF.getFrameInfo().getStackSize();
  MachineBasicBlock::iterator MBBI = MBB.getFirstTerminator();
  DebugLoc DL = MBBI != MBB.end() ? MBBI->getDebugLoc() : DebugLoc();

  MachineFrameInfo &MFI = MF.getFrameInfo();
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  bool NeedsCFI =
      StackSize != 0 || hasFP(MF) || !MFI.getCalleeSavedInfo().empty();

  // Insert a CFI directive at Pos (which is the position *after* the
  // instruction whose effect it describes), so an asynchronous unwind from any
  // point in the epilogue observes the correct state.
  auto InsertCFI = [&](MachineBasicBlock::iterator Pos,
                       const MCCFIInstruction &Inst) {
    if (!NeedsCFI)
      return;
    unsigned Idx = MF.addFrameInst(Inst);
    BuildMI(MBB, Pos, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(Idx)
        .setMIFlag(MachineInstr::FrameDestroy);
  };

  if (hasFP(MF)) {
    // Restore $30 from the frame pointer (undoing any variable allocation),
    // then restore the caller's $15 and deallocate the fixed frame.  All of
    // that follows the callee-saved reloads, which PEI placed above this point
    // and which still reach their slots through $15.
    copyReg(MBB, MBBI, DL, TII, Alpha::R30, Alpha::R15,
            MachineInstr::FrameDestroy);
    // $30 now holds the frame bottom (still equal to $15), so re-anchor the CFA
    // to $30 before $15 is clobbered by its reload.
    InsertCFI(MBBI,
              MCCFIInstruction::cfiDefCfa(
                  nullptr, TRI->getDwarfRegNum(Alpha::R30, true), StackSize));

    // $30 now equals the frame bottom, so reach the save slot through it (the
    // caller's $15 is about to be restored, so it cannot be the base).
    int FPSlot = AFI->getFramePointerSaveIndex();
    int64_t Off =
        MF.getFrameInfo().getObjectOffset(FPSlot) + (int64_t)StackSize;
    Register LoadBase = materializeFrameBase(MBB, MBBI, DL, TII, Alpha::R30,
                                             Off, MachineInstr::FrameDestroy);
    BuildMI(MBB, MBBI, DL, TII.get(Alpha::LDQ), Alpha::R15)
        .addReg(LoadBase)
        .addImm(Off)
        .setMIFlag(MachineInstr::FrameDestroy);
    InsertCFI(MBBI, MCCFIInstruction::createRestore(
                        nullptr, TRI->getDwarfRegNum(Alpha::R15, true)));
  }

  // Mark each callee-saved register restored.  Prologue/epilogue insertion puts
  // the reloads immediately before this point, so one position after all of
  // them describes every one: a .cfi_restore that arrives late is still correct
  // -- until it does, the unwinder reads the save slot, which still holds the
  // value -- whereas searching backwards for a definition of the register
  // matches any definition rather than the reload, and finds none at all when
  // there is no reload to find.
  for (const CalleeSavedInfo &CSI : MFI.getCalleeSavedInfo())
    InsertCFI(MBBI, MCCFIInstruction::createRestore(
                        nullptr, TRI->getDwarfRegNum(CSI.getReg(), true)));

  adjustStack(MBB, MBBI, DL, TII, StackSize, MachineInstr::FrameDestroy);
  // The frame is gone: the CFA is the stack pointer with no offset.
  InsertCFI(MBBI, MCCFIInstruction::cfiDefCfaOffset(nullptr, 0));
}

void AlphaFrameLowering::resetCFIToInitialState(MachineBasicBlock &MBB) const {
  // Emit the CFI that returns the unwind state to what it was at function
  // entry: the CFA is the stack pointer, and every callee-saved register holds
  // its original value.  The CFIFixup pass uses this when a block that follows
  // an epilogue in layout order still needs the no-frame state.
  MachineFunction &MF = *MBB.getParent();
  const AlphaInstrInfo &TII = *MF.getSubtarget<AlphaSubtarget>().getInstrInfo();
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  DebugLoc DL;
  auto EmitCFI = [&](const MCCFIInstruction &Inst) {
    unsigned Idx = MF.addFrameInst(Inst);
    BuildMI(MBB, MBB.begin(), DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(Idx);
  };
  EmitCFI(MCCFIInstruction::cfiDefCfa(
      nullptr, TRI->getDwarfRegNum(Alpha::R30, true), 0));
  // $15 is reserved when it is the frame pointer, so it is saved through its
  // own slot rather than by prologue/epilogue insertion and does not appear in
  // getCalleeSavedInfo().  The prologue still gives it an offset rule, so a
  // reset that skipped it would leave that rule standing and send an unwinder
  // to a slot in a frame that no longer exists.
  if (hasFP(MF))
    EmitCFI(MCCFIInstruction::createSameValue(
        nullptr, TRI->getDwarfRegNum(Alpha::R15, true)));
  for (const CalleeSavedInfo &CSI : MF.getFrameInfo().getCalleeSavedInfo())
    EmitCFI(MCCFIInstruction::createSameValue(
        nullptr, TRI->getDwarfRegNum(CSI.getReg(), true)));
}

bool AlphaFrameLowering::enableShrinkWrapping(const MachineFunction &MF) const {
  // Keep the conventional code flow when not optimizing.
  return !MF.getFunction().hasOptNone();
}

bool AlphaFrameLowering::hasReservedCallFrame(const MachineFunction &MF) const {
  // A call passes its stack arguments at fixed offsets from the stack pointer,
  // so the space for the largest of them is part of the frame and no call
  // moves the stack pointer.  The default answer would be no as soon as the
  // function has a frame pointer, which would leave that space uncounted and
  // let a spill slot land on top of an outgoing argument.
  //
  // A variable-sized allocation is the exception: it moves the stack pointer,
  // so the argument area cannot keep a fixed place in the frame and has to be
  // carved out around each call instead.
  return !MF.getFrameInfo().hasVarSizedObjects();
}

MachineBasicBlock::iterator AlphaFrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  // With the call frame reserved on entry, the markers just get removed.
  if (!hasReservedCallFrame(MF)) {
    // Otherwise make room for the outgoing arguments below whatever the stack
    // pointer now points at, and take it back afterwards, keeping the stack
    // pointer aligned across the call.
    const AlphaInstrInfo &TII =
        *MF.getSubtarget<AlphaSubtarget>().getInstrInfo();
    int64_t Amount = alignTo(I->getOperand(0).getImm(), getStackAlign());
    if (Amount) {
      if (I->getOpcode() == TII.getCallFrameSetupOpcode())
        Amount = -Amount;
      adjustStack(MBB, I, I->getDebugLoc(), TII, Amount);
    }
  }
  return MBB.erase(I);
}

bool AlphaFrameLowering::hasFPImpl(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  // A frame pointer is needed when the stack pointer moves during the function,
  // and when generic code marks the frame address taken, since that address
  // then has to name something that does not move.  (llvm.frameaddress itself
  // names the incoming stack pointer instead; see LowerFRAMEADDR.)  It is also
  // needed whenever the user asks for one: -fno-omit-frame-pointer reaches
  // here as DisableFramePointerElim, and without this test the option does
  // nothing at all on Alpha.
  // A realigned frame needs one too, to reach what the realignment leaves
  // behind; see assignCalleeSavedSpillSlots.
  return MF.disableFramePointerElim() || MFI.hasVarSizedObjects() ||
         MFI.isFrameAddressTaken() ||
         MF.getSubtarget().getRegisterInfo()->hasStackRealignment(MF);
}
