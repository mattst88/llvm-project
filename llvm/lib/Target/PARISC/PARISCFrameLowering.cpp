//===-- PARISCFrameLowering.cpp - PARISC Frame Lowering -------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCFrameLowering.h"
#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/PseudoSourceValue.h"
#include "llvm/CodeGen/RegisterScavenging.h"
#include "llvm/MC/MCDwarf.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

// Split Val into PA-RISC L%/R% components.
// Returns {Hi (21-bit), Lo (11-bit signed)} such that (Hi << 11) + Lo == Val.
static std::pair<int64_t, int64_t> splitPARISC(int64_t Val) {
  int64_t Lo = Val % 2048;
  if (Lo < -1024)
    Lo += 2048;
  else if (Lo >= 1024)
    Lo -= 2048;
  return {(Val - Lo) / 2048, Lo};
}

// Emit a SP adjustment that handles both small (LDO) and large (ADDIL+LDO)
// sizes.
static void emitSPAdjust(MachineBasicBlock &MBB,
                         MachineBasicBlock::iterator MBBI,
                         const PARISCInstrInfo &TII, DebugLoc DL,
                         int64_t Adjust) {
  if (isInt<14>(Adjust)) {
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::LDO), PARISC::R30)
        .addReg(PARISC::R30)
        .addImm(Adjust);
  } else {
    auto [Hi, Lo] = splitPARISC(Adjust);
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::ADDIL))
        .addImm(Hi)
        .addReg(PARISC::R30);
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::LDO), PARISC::R30)
        .addReg(PARISC::R1)
        .addImm(Lo);
  }
}

// Emit a frame store `Opc SrcReg, Off(BaseReg)`, materializing the address via
// ADDIL+base into %r1 when Off is outside the 14-bit displacement range (large
// frames).  %r1 is the ABI scratch register and is free at prologue/epilogue.
static void emitLargeFrameStore(MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator MBBI,
                                const PARISCInstrInfo &TII, DebugLoc DL,
                                unsigned Opc, Register SrcReg, Register BaseReg,
                                int64_t Off) {
  if (isInt<14>(Off)) {
    BuildMI(MBB, MBBI, DL, TII.get(Opc))
        .addReg(SrcReg)
        .addReg(BaseReg)
        .addImm(Off);
  } else {
    auto [Hi, Lo] = splitPARISC(Off);
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::ADDIL)).addImm(Hi).addReg(BaseReg);
    BuildMI(MBB, MBBI, DL, TII.get(Opc))
        .addReg(SrcReg)
        .addReg(PARISC::R1)
        .addImm(Lo);
  }
}

// Emit a frame load `Opc DstReg, Off(BaseReg)`, with the same large-offset
// handling as emitLargeFrameStore.
static void emitLargeFrameLoad(MachineBasicBlock &MBB,
                               MachineBasicBlock::iterator MBBI,
                               const PARISCInstrInfo &TII, DebugLoc DL,
                               unsigned Opc, Register DstReg, Register BaseReg,
                               int64_t Off) {
  if (isInt<14>(Off)) {
    BuildMI(MBB, MBBI, DL, TII.get(Opc), DstReg).addReg(BaseReg).addImm(Off);
  } else {
    auto [Hi, Lo] = splitPARISC(Off);
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::ADDIL)).addImm(Hi).addReg(BaseReg);
    BuildMI(MBB, MBBI, DL, TII.get(Opc), DstReg).addReg(PARISC::R1).addImm(Lo);
  }
}

// PA-RISC stack grows upward (toward higher addresses).
// LocalAreaOffset=0 means the first local variable is right at the incoming SP.
// The PA-RISC stack pointer is 64-byte aligned, and it has to stay that way
// rather than merely start that way: frame sizes are rounded to the stack
// alignment, so declaring 8 here let every call shave the stack pointer down
// to an 8-byte boundary.  Nothing complained, because nothing checks -- but a
// local whose type asks for more alignment than that then did not get it, and
// the generic code believes such a local's address.  The kernel's
// call_single_data_t is __aligned(32), and given a 32-byte-aligned alloca
// LLVM folds the address arithmetic for its fields from add into or; at an
// address that was really only 16-byte aligned two of the fields then landed
// on top of two others.
PARISCFrameLowering::PARISCFrameLowering(const PARISCSubtarget &STI)
    : TargetFrameLowering(StackGrowsUp, Align(64), /*LocalAreaOffset=*/0,
                          Align(64)),
      STI(STI) {}

// Returns the final frame size: the PEI-computed size plus the ABI
// callee-scratch reservation, which PEI knows nothing about.
//
// This is NOT idempotent -- it adds the reservation to whatever size it is
// given -- so it must be called exactly once, from emitPrologue, which stores
// the result with MFI.setStackSize().  Everything afterwards (notably
// eliminateFrameIndex, since PEI inserts the prologue before it replaces frame
// indices) must read MFI.getStackSize() instead of calling this again.
uint64_t
PARISCFrameLowering::computeFinalStackSize(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  uint64_t StackSize = MFI.getStackSize();
  // A leaf's locals run up to its stack pointer.  With a transfer slot at
  // -16(%sp) as well, keep them below it.
  if (!MFI.hasCalls())
    return alignTo(
        StackSize &&
                MF.getInfo<PARISCMachineFunctionInfo>()->getTransferSlotFI()
            ? StackSize + 16
            : StackSize,
        getStackAlign());
  // PEI has already rounded the locals up to the stack alignment, and added
  // the largest call frame, which the reservation below covers again.  Start
  // from the objects' extent instead, so that a function with a few words of
  // locals gets gcc's 64-byte frame rather than two alignments' worth.  A
  // dynamic allocation relies on the rounded layout (see
  // processFunctionBeforeFrameFinalized), and an over-aligned local on PEI's
  // padding, so those keep it.
  if (!MFI.hasVarSizedObjects() && MFI.getMaxAlign() <= getStackAlign()) {
    StackSize = 0;
    for (int FI = 0, E = MFI.getObjectIndexEnd(); FI != E; ++FI)
      if (!MFI.isDeadObjectIndex(FI))
        StackSize = std::max<uint64_t>(StackSize, MFI.getObjectOffset(FI) +
                                                      MFI.getObjectSize(FI));
  }
  return std::max(alignTo(StackSize + getCallScratchSize(MFI), getStackAlign()),
                  MinFrameSize);
}

uint64_t
PARISCFrameLowering::getCallScratchSize(const MachineFrameInfo &MFI) const {
  if (!MFI.hasCalls())
    return 0;
  // Reserve the area at the top of the frame that a callee reads and writes
  // through its incoming stack pointer: the frame marker, the argument
  // registers' home slots, and the stack arguments.
  uint64_t MaxCFSize = MFI.getMaxCallFrameSize();
  // Wide ABI: the outgoing argument block runs from the frame marker just below
  // the stack pointer (48 bytes) through the stack arguments to the eight
  // register home slots 64 bytes below the argument pointer, so a call needs
  // 112 bytes plus room for the stack arguments it passes.  Narrow, the
  // 32-byte frame marker and the four home slots at -36 .. -48 come to 48
  // bytes, and the stack arguments start at -52, so a call needs 48 bytes
  // plus its stack arguments; gcc's minimal 64-byte frame is that rounded up.
  // A variadic narrow callee spills no further than -48.
  return STI.isWide() ? 112 + alignTo(MaxCFSize, (uint64_t)16) : 48 + MaxCFSize;
}

// Move the transfer slots whose accesses allow it to -16(%sp), where gcc keeps
// them: in the frame marker a callee would use, which is free until the next
// call.  A slot qualifies when every reference is a load or store, all of them
// in one block starting with a store, with no call, inline asm or change to
// the stack pointer among them, and no other moved slot's among them either.
// A leaf with nothing else on the stack then needs no frame, as gcc's does.
// Narrow only: the wide ABI keeps the return pointer at -16.  And not with a
// dynamic allocation, whose block can run up to the stack pointer.  The slots
// left over, multiplies running side by side, share frame slots by colouring
// their ranges, or a block of them would take 8 bytes each.
static void collapseTransferSlots(MachineFunction &MF) {
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  if (MF.getSubtarget<PARISCSubtarget>().isWide() || MFI.hasVarSizedObjects() ||
      FuncInfo->getTransferFIs().empty())
    return;

  struct Range {
    const MachineBasicBlock *MBB = nullptr;
    unsigned First = 0, Last = 0;
    bool OK = true;
  };
  SmallDenseMap<int, Range, 8> Ranges;
  for (int FI : FuncInfo->getTransferFIs())
    if (!MFI.isDeadObjectIndex(FI))
      Ranges[FI];
  DenseMap<const MachineBasicBlock *, SmallVector<unsigned, 4>> Barriers;
  for (const MachineBasicBlock &MBB : MF) {
    unsigned Idx = 0;
    for (const MachineInstr &MI : MBB) {
      ++Idx;
      if (MI.isCall() || MI.isInlineAsm() ||
          MI.modifiesRegister(PARISC::R30, TRI))
        Barriers[&MBB].push_back(Idx);
      for (unsigned I = 0, E = MI.getNumOperands(); I != E; ++I) {
        const MachineOperand &MO = MI.getOperand(I);
        if (!MO.isFI())
          continue;
        auto It = Ranges.find(MO.getIndex());
        if (It == Ranges.end())
          continue;
        Range &R = It->second;
        bool Access = (MI.mayLoad() || MI.mayStore()) && !MI.isCall() &&
                      I + 1 != E && MI.getOperand(I + 1).isImm();
        if (!Access || (R.MBB && R.MBB != &MBB) || (!R.MBB && !MI.mayStore()))
          R.OK = false;
        if (!R.MBB) {
          R.MBB = &MBB;
          R.First = Idx;
        }
        R.Last = Idx;
      }
    }
  }

  SmallVector<std::pair<int, Range>, 8> Cands;
  for (auto &[FI, R] : Ranges)
    if (R.OK && R.MBB)
      Cands.push_back({FI, R});
  llvm::sort(Cands, [](const auto &A, const auto &B) {
    if (A.second.MBB != B.second.MBB)
      return A.second.MBB->getNumber() < B.second.MBB->getNumber();
    return A.second.First < B.second.First;
  });
  // Where each slot goes, and how far into it: the fixed slot, or another
  // frame slot that is free for its range.
  SmallDenseMap<int, std::pair<int, unsigned>, 8> Moved;
  struct Colour {
    int FI;
    const MachineBasicBlock *MBB;
    unsigned Last;
  };
  SmallVector<Colour, 8> Colours;
  // The fixed slot's two words, each free after the range it last took: a
  // word's transfer takes either, which lets the two operands of a divide
  // both go there, and a doubleword's takes both.
  int SlotFI = INT_MAX;
  const MachineBasicBlock *PrevMBB[2] = {nullptr, nullptr};
  unsigned PrevLast[2] = {0, 0};
  for (auto &[FI, R] : Cands) {
    auto FreeWord = [&, &R = R](unsigned W) {
      return R.MBB != PrevMBB[W] || R.First > PrevLast[W];
    };
    bool Word = MFI.getObjectSize(FI) <= 4;
    int W = FreeWord(0) && (Word || FreeWord(1)) ? 0
            : Word && FreeWord(1)                ? 1
                                                 : -1;
    if (W >= 0 &&
        llvm::none_of(Barriers.lookup(R.MBB), [&, &R = R](unsigned B) {
          return B > R.First && B < R.Last;
        })) {
      if (SlotFI == INT_MAX) {
        SlotFI = MFI.CreateFixedObject(8, -16, /*IsImmutable=*/false);
        FuncInfo->setTransferSlotFI(SlotFI);
      }
      Moved[FI] = {SlotFI, 4 * W};
      for (int I = W, E = Word ? W + 1 : 2; I != E; ++I) {
        PrevMBB[I] = R.MBB;
        PrevLast[I] = R.Last;
      }
      continue;
    }
    auto Free = llvm::find_if(Colours, [&, &R = R](const Colour &C) {
      return C.MBB != R.MBB || C.Last < R.First;
    });
    if (Free == Colours.end()) {
      Colours.push_back({FI, R.MBB, R.Last});
      continue;
    }
    // A doubleword's slot can take a word's colour, so the shared slot has
    // to hold the larger of them.
    if (MFI.getObjectSize(FI) > MFI.getObjectSize(Free->FI))
      MFI.setObjectSize(Free->FI, MFI.getObjectSize(FI));
    if (MFI.getObjectAlign(FI) > MFI.getObjectAlign(Free->FI))
      MFI.setObjectAlignment(Free->FI, MFI.getObjectAlign(FI));
    Moved[FI] = {Free->FI, 0};
    Free->MBB = R.MBB;
    Free->Last = R.Last;
  }
  if (Moved.empty())
    return;

  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : MBB) {
      bool Changed = false;
      for (unsigned I = 0, E = MI.getNumOperands(); I != E; ++I) {
        MachineOperand &MO = MI.getOperand(I);
        if (MO.isFI() && Moved.count(MO.getIndex())) {
          auto [To, Delta] = Moved.lookup(MO.getIndex());
          MO.setIndex(To);
          // Only slots whose every reference is a load or store, with its
          // offset next, go to the second word.
          if (Delta)
            MI.getOperand(I + 1).setImm(MI.getOperand(I + 1).getImm() + Delta);
          Changed = true;
        }
      }
      if (!Changed)
        continue;
      // The slots now share one location, so each access has to say so, or
      // the scheduler and the delay-slot filler would reorder them.
      SmallVector<MachineMemOperand *, 1> MMOs;
      for (MachineMemOperand *MMO : MI.memoperands()) {
        auto *PSV = dyn_cast_if_present<FixedStackPseudoSourceValue>(
            MMO->getPseudoValue());
        if (PSV && Moved.count(PSV->getFrameIndex())) {
          auto [To, Delta] = Moved.lookup(PSV->getFrameIndex());
          MMO = MF.getMachineMemOperand(MMO,
                                        MachinePointerInfo::getFixedStack(
                                            MF, To, MMO->getOffset() + Delta),
                                        MMO->getMemoryType());
        }
        MMOs.push_back(MMO);
      }
      MI.setMemRefs(MF, MMOs);
    }
  }
  for (auto &[FI, Unused] : Moved)
    MFI.RemoveStackObject(FI);
}

// Called by PEI before it finalizes frame object offsets.  Allocate the R3
// (frame pointer) save slot here, as a fixed object at the frame's base: PEI
// then places the callee-saved register slots and the locals above it.  That
// is where gcc keeps the caller's frame pointer, so the frames form one chain
// whichever compiler built them, and __builtin_frame_address can walk it.
void PARISCFrameLowering::processFunctionBeforeFrameFinalized(
    MachineFunction &MF, RegScavenger *RS) const {
  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  collapseTransferSlots(MF);
  // R3 is 64-bit in wide mode, so its save slot must be 8 bytes.
  unsigned Sz = MF.getSubtarget<PARISCSubtarget>().isWide() ? 8 : 4;
  if (hasFP(MF)) {
    int FI = MFI.CreateFixedObject(Sz, 0, /*IsImmutable=*/false);
    FuncInfo->setFPSaveFI(FI);
  }

  // A dynamic allocation's block starts below the outgoing-call area, which is
  // known from here on (PEI has computed the call frames).  Rounding the area
  // up to the stack alignment keeps the block aligned, and the frame still
  // has room for it: a function with variable-sized objects has its locals
  // rounded up to the stack alignment, so the frame's top alignTo(Scratch)
  // bytes hold nothing else.
  if (!MFI.hasVarSizedObjects() &&
      !MF.getInfo<PARISCMachineFunctionInfo>()->hasDynAllocAddr())
    return;
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();
  int64_t Scratch = alignTo(getCallScratchSize(MFI), getStackAlign());
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : llvm::make_early_inc_range(MBB)) {
      unsigned Opc = MI.getOpcode();
      if (Opc != PARISC::DYNALLOC_ADDR && Opc != PARISC::DYNALLOC_ADDR64)
        continue;
      unsigned LdoOpc =
          Opc == PARISC::DYNALLOC_ADDR ? PARISC::LDO : PARISC::LDO64;
      Register Dst = MI.getOperand(0).getReg();
      Register Src = MI.getOperand(1).getReg();
      DebugLoc DL = MI.getDebugLoc();
      if (Scratch == 0) {
        BuildMI(MBB, MI, DL, TII.get(PARISC::COPY), Dst).addReg(Src);
      } else if (isInt<14>(-Scratch)) {
        BuildMI(MBB, MI, DL, TII.get(LdoOpc), Dst).addReg(Src).addImm(-Scratch);
      } else {
        auto [Hi, Lo] = splitPARISC(-Scratch);
        BuildMI(MBB, MI, DL, TII.get(PARISC::ADDIL)).addImm(Hi).addReg(Src);
        BuildMI(MBB, MI, DL, TII.get(LdoOpc), Dst)
            .addReg(PARISC::R1)
            .addImm(Lo);
      }
      MI.eraseFromParent();
    }
  }
}

// %r2 goes in its slot in the caller's frame marker before the frame is
// allocated, with gcc's `stw %r2,-20(%sp)` (`std %r2,-16(%sp)` wide): the
// Linux kernel's unwinder finds the return pointer by looking for exactly that
// instruction in a prologue.  emitPrologue allocates the frame after it.  The
// other registers are spilled into the frame as usual, marked as frame setup
// so that emitPrologue can place their CFI after the stores.
bool PARISCFrameLowering::spillCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    ArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  MachineFunction &MF = *MBB.getParent();
  const TargetInstrInfo &TII = *STI.getInstrInfo();
  bool Wide = STI.isWide();
  for (const CalleeSavedInfo &CS : CSI) {
    if (CS.isSpilledToReg()) {
      spillCalleeSavedRegister(MBB, MI, CS, &TII, TRI);
      continue;
    }
    int FI = CS.getFrameIdx();
    if (CS.getReg() != PARISC::R2) {
      TII.storeRegToStackSlot(MBB, MI, CS.getReg(), true, FI,
                              TRI->getMinimalPhysRegClass(CS.getReg()),
                              Register(), MachineInstr::FrameSetup);
      continue;
    }
    MachineFrameInfo &MFI = MF.getFrameInfo();
    MachineMemOperand *MMO = MF.getMachineMemOperand(
        MachinePointerInfo::getFixedStack(MF, FI), MachineMemOperand::MOStore,
        MFI.getObjectSize(FI), MFI.getObjectAlign(FI));
    BuildMI(MBB, MBB.begin(), DebugLoc(),
            TII.get(Wide ? PARISC::STD : PARISC::STW))
        .addReg(PARISC::R2)
        .addReg(PARISC::R30)
        .addImm(MFI.getObjectOffset(FI))
        .addMemOperand(MMO)
        .setMIFlag(MachineInstr::FrameSetup);
  }
  return true;
}

// Record each callee-saved register's location relative to the CFA.
void PARISCFrameLowering::emitCalleeSavedCFI(MachineFunction &MF,
                                             MachineBasicBlock &MBB,
                                             MachineBasicBlock::iterator MBBI,
                                             const DebugLoc &DL) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();
  const TargetRegisterInfo &TRI = *MF.getSubtarget().getRegisterInfo();
  const auto &CSI = MFI.getCalleeSavedInfo();
  for (const CalleeSavedInfo &CS : CSI) {
    int64_t Offset = MFI.getObjectOffset(CS.getFrameIdx());
    unsigned DwarfReg = TRI.getDwarfRegNum(CS.getReg(), true);
    unsigned CFIIdx = MF.addFrameInst(
        MCCFIInstruction::createOffset(nullptr, DwarfReg, Offset));
    BuildMI(MBB, MBBI, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(CFIIdx)
        .setMIFlag(MachineInstr::FrameSetup);

    // A DWARF floating-point register on PA-RISC is a 32-bit *half* of an FP
    // register: %frNL is 24 + 2*N and %frNR is 25 + 2*N.  Spilling a 64-bit
    // %frN therefore saves two DWARF registers, and GCC emits a .cfi_offset
    // for each.  The record above names only the left half (FR64 aliases its
    // FR32 sub-register), so describe the right half too -- otherwise an
    // unwinder restores just the upper four bytes of the register.
    // Only in the narrow ABI: the wide one measures a saved register's
    // offset in doublewords, so a half at four bytes cannot be expressed and
    // GNU as rejects it outright.  There the one record covers the register.
    if (!MF.getSubtarget<PARISCSubtarget>().isWide() &&
        PARISC::FPR64RegClass.contains(CS.getReg())) {
      unsigned CFIIdxLow = MF.addFrameInst(
          MCCFIInstruction::createOffset(nullptr, DwarfReg + 1, Offset + 4));
      BuildMI(MBB, MBBI, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
          .addCFIIndex(CFIIdxLow)
        .setMIFlag(MachineInstr::FrameSetup);
    }
  }
}

void PARISCFrameLowering::emitPrologue(MachineFunction &MF,
                                       MachineBasicBlock &MBB) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL;

  // In wide mode R3 is 64-bit and must be saved/restored with std/ldd.
  bool Wide = MF.getSubtarget<PARISCSubtarget>().isWide();
  unsigned StOpc = Wide ? PARISC::STD : PARISC::STW;

  uint64_t StackSize = computeFinalStackSize(MF);
  MFI.setStackSize(StackSize);

  // %r2's save addresses the incoming stack pointer; allocate after it.
  if (MBBI != MBB.end() && MBBI->getFlag(MachineInstr::FrameSetup) &&
      MBBI->mayStore() && MBBI->getOperand(0).getReg() == PARISC::R2)
    ++MBBI;

  // So is %r19's, into the frame marker's slot for it.
  auto *LinkageInfo = MF.getInfo<PARISCMachineFunctionInfo>();
  if (LinkageInfo->getLinkageSaveFI() != INT_MAX)
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::STW))
        .addReg(PARISC::R19)
        .addReg(PARISC::R30)
        .addImm(-32)
        .setMIFlag(MachineInstr::FrameSetup);

  if (StackSize == 0) {
    // Without a frame, %r2 may still be saved, in the caller's frame marker.
    if (MF.needsFrameMoves())
      emitCalleeSavedCFI(MF, MBB, MBBI, DL);
    return;
  }

  // Grow the stack upward; use ADDIL+LDO for frames too large for LDO alone.
  emitSPAdjust(MBB, MBBI, TII, DL, (int64_t)StackSize);

  // Each CFI record follows the instruction that makes it true, so that the
  // table is right at every instruction, as gcc's is.
  // CFA = R30 + (-StackSize) = old SP.
  if (MF.needsFrameMoves()) {
    unsigned CFIIndex = MF.addFrameInst(
        MCCFIInstruction::cfiDefCfaOffset(nullptr, -(int64_t)StackSize));
    BuildMI(MBB, MBBI, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
        .addCFIIndex(CFIIndex)
        .setMIFlag(MachineInstr::FrameSetup);
  }

  // Save R3 (callee-saved) before overwriting it with the frame pointer value.
  // Then set R3 = incoming SP = current R30 - StackSize.
  if (hasFP(MF)) {
    auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();
    int64_t FPSaveOff =
        MFI.getObjectOffset(FuncInfo->getFPSaveFI()) - (int64_t)StackSize;
    emitLargeFrameStore(MBB, MBBI, TII, DL, StOpc, PARISC::R3, PARISC::R30,
                        FPSaveOff);
    // R3 is reserved (not in CalleeSavedInfo), so record its save location
    // explicitly. The old R3 is at CFA + FPSaveFI offset, which lets
    // libunwind restore the caller's frame pointer when unwinding.
    unsigned DwarfFP =
        MF.getSubtarget().getRegisterInfo()->getDwarfRegNum(PARISC::R3, true);
    if (MF.needsFrameMoves()) {
      int64_t FPOffset = MFI.getObjectOffset(FuncInfo->getFPSaveFI());
      unsigned CFIIdx = MF.addFrameInst(
          MCCFIInstruction::createOffset(nullptr, DwarfFP, FPOffset));
      BuildMI(MBB, MBBI, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
          .addCFIIndex(CFIIdx)
        .setMIFlag(MachineInstr::FrameSetup);
    }

    if (isInt<14>(-(int64_t)StackSize)) {
      BuildMI(MBB, MBBI, DL, TII.get(PARISC::LDO), PARISC::R3)
          .addReg(PARISC::R30)
          .addImm(-(int64_t)StackSize);
    } else {
      auto [FPHi, FPLo] = splitPARISC(-(int64_t)StackSize);
      BuildMI(MBB, MBBI, DL, TII.get(PARISC::ADDIL))
          .addImm(FPHi)
          .addReg(PARISC::R30);
      BuildMI(MBB, MBBI, DL, TII.get(PARISC::LDO), PARISC::R3)
          .addReg(PARISC::R1)
          .addImm(FPLo);
    }
    // CFA = R3 + 0 (R3 = incoming SP).
    if (MF.needsFrameMoves()) {
      unsigned CFIIdx =
          MF.addFrameInst(MCCFIInstruction::cfiDefCfa(nullptr, DwarfFP, 0));
      BuildMI(MBB, MBBI, DL, TII.get(TargetOpcode::CFI_INSTRUCTION))
          .addCFIIndex(CFIIdx)
        .setMIFlag(MachineInstr::FrameSetup);
    }
  }

  // The callee-saved registers' records go after their stores.
  if (MF.needsFrameMoves()) {
    while (MBBI != MBB.end() && MBBI->getFlag(MachineInstr::FrameSetup))
      ++MBBI;
    emitCalleeSavedCFI(MF, MBB, MBBI, DL);
  }
}

void PARISCFrameLowering::emitEpilogue(MachineFunction &MF,
                                       MachineBasicBlock &MBB) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();

  // A shrink-wrapped restore block need not end in a return, or in anything.
  MachineBasicBlock::iterator MBBI = MBB.getFirstTerminator();
  DebugLoc DL = MBBI != MBB.end() ? MBBI->getDebugLoc() : DebugLoc();

  // In wide mode R3 is 64-bit and must be reloaded with ldd.
  bool Wide = MF.getSubtarget<PARISCSubtarget>().isWide();
  unsigned LdOpc = Wide ? PARISC::LDD : PARISC::LDW;

  uint64_t StackSize = MFI.getStackSize();
  if (StackSize == 0)
    return;

  auto *FuncInfo = MF.getInfo<PARISCMachineFunctionInfo>();

  // When the function has dynamic stack allocation (alloca / VLA), SP has moved
  // by an unknown amount, so neither the saved-register slots nor the incoming
  // SP can be reached at a fixed offset from the current SP.  The frame pointer
  // R3 holds the incoming SP, and every save slot sits at R3 + ObjectOffset, so
  // restore through R3 and recover SP from it.
  if (MFI.hasVarSizedObjects()) {
    assert(hasFP(MF) && "alloca function must have a frame pointer");
    // SP = incoming SP = R3.  Do this before clobbering R3 below.
    BuildMI(MBB, MBBI, DL, TII.get(PARISC::COPY), PARISC::R30)
        .addReg(PARISC::R3);
    // Restore the caller's R3 from its slot, now reachable off the restored SP.
    emitLargeFrameLoad(MBB, MBBI, TII, DL, LdOpc, PARISC::R3, PARISC::R30,
                       MFI.getObjectOffset(FuncInfo->getFPSaveFI()));
    return;
  }

  // Restore R3 (frame pointer / callee-saved) before shrinking the stack.
  if (hasFP(MF)) {
    int64_t FPSaveOff =
        MFI.getObjectOffset(FuncInfo->getFPSaveFI()) - (int64_t)StackSize;
    emitLargeFrameLoad(MBB, MBBI, TII, DL, LdOpc, PARISC::R3, PARISC::R30,
                       FPSaveOff);
  }

  // Shrink the stack back; use ADDIL+LDO for large frames.
  emitSPAdjust(MBB, MBBI, TII, DL, -(int64_t)StackSize);
}

MachineBasicBlock::iterator PARISCFrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  return MBB.erase(I);
}

bool PARISCFrameLowering::hasFPImpl(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  // A function whose frame address is taken needs a real frame pointer to
  // hand out: getFrameRegister() answers with the stack pointer when there is
  // none, and the stack pointer moves.  __builtin_frame_address and the
  // setjmp lowering that stores the frame address in the jump buffer are the
  // callers that care.
  return MFI.hasVarSizedObjects() || MFI.isFrameAddressTaken() ||
         MF.disableFramePointerElim();
}
