//===-- PARISCRegisterInfo.cpp - PARISC Register Information --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCRegisterInfo.h"
#include "PARISC.h"
#include "PARISCFrameLowering.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Target/TargetMachine.h"

#define GET_REGINFO_TARGET_DESC
#include "PARISCGenRegisterInfo.inc"

using namespace llvm;

PARISCRegisterInfo::PARISCRegisterInfo(bool IsWide)
    : PARISCGenRegisterInfo(/*RA=*/PARISC::R2, /*DwarfFlavour=*/IsWide + 2,
                            /*EHFlavour=*/IsWide),
      IsWide(IsWide) {}

static cl::opt<unsigned> CSRFirstUseCost(
    "parisc-csr-first-use-cost", cl::Hidden, cl::init(5),
    cl::desc("Cost of a callee-saved register's first use, in entry "
             "frequencies"));

static cl::opt<unsigned> CSRCostMaxLoopingSize(
    "parisc-csr-cost-max-looping-size", cl::Hidden, cl::init(800),
    cl::desc("Largest function with a loop, in instructions, that gets a "
             "callee-saved register first-use cost"));

// A cost on the first use of a callee-saved register keeps the register
// allocator out of them on a function's cheap paths, so shrink-wrapping can
// leave the prologue off a fast path that returns without a call, as in
// CPython's small-integer and allocator fast paths. Elsewhere it only trades
// callee-saved registers for spills, so it is limited to functions where such
// a path can exist:
//  - none with a computed goto: an interpreter's dispatch loop needs every
//    register it can get, and never returns quickly;
//  - a function with a loop only if some path from the entry reaches a
//    return without a call, and only a small one: a large one keeps its
//    prologue in the entry anyway (bzip2's BZ2_bzDecompress), and the cost
//    then only adds spills.
unsigned
PARISCRegisterInfo::getCSRFirstUseCost(const MachineFunction &MF) const {
  if (CSRFirstUseCost == 0)
    return 0;
  if (any_of(MF, [](const MachineBasicBlock &MBB) {
        return MBB.isIRBlockAddressTaken();
      }))
    return 0;

  // A cycle shows up as an edge to a block no later in reverse post-order.
  DenseMap<const MachineBasicBlock *, unsigned> RPONum;
  ReversePostOrderTraversal<const MachineFunction *> RPOT(&MF);
  for (const MachineBasicBlock *MBB : RPOT)
    RPONum[MBB] = RPONum.size();
  bool Cyclic = any_of(RPOT, [&](const MachineBasicBlock *MBB) {
    return any_of(MBB->successors(), [&](const MachineBasicBlock *Succ) {
      return RPONum.lookup(Succ) <= RPONum.lookup(MBB);
    });
  });
  if (!Cyclic)
    return CSRFirstUseCost;

  unsigned Size = 0;
  for (const MachineBasicBlock &MBB : MF)
    Size += MBB.size();
  if (Size > CSRCostMaxLoopingSize)
    return 0;

  // Is there a path from the entry to a return that makes no call?
  SmallVector<const MachineBasicBlock *, 16> Work{&MF.front()};
  SmallPtrSet<const MachineBasicBlock *, 32> Seen{&MF.front()};
  while (!Work.empty()) {
    const MachineBasicBlock *MBB = Work.pop_back_val();
    if (any_of(*MBB, [](const MachineInstr &MI) { return MI.isCall(); }))
      continue;
    if (MBB->isReturnBlock())
      return CSRFirstUseCost;
    for (const MachineBasicBlock *Succ : MBB->successors())
      if (Seen.insert(Succ).second)
        Work.push_back(Succ);
  }
  return 0;
}

const TargetRegisterClass *
PARISCRegisterInfo::getMinimalPhysRegClass(MCRegister Reg) const {
  // In narrow mode keep GPRs in the 32-bit class so callee-saved spill slots
  // and reg-reg copies stay 4 bytes; GPRC64 is a wide-mode-only refinement.
  if (!IsWide && PARISC::GPRCRegClass.contains(Reg))
    return &PARISC::GPRCRegClass;
  return PARISCGenRegisterInfo::getMinimalPhysRegClass(Reg);
}

const MCPhysReg *
PARISCRegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  if (!IsWide && MF->getFunction().getCallingConv() == CallingConv::PreserveNone)
    return CSR_PARISC_PreserveNone_SaveList;
  if (MF->getSubtarget<PARISCSubtarget>().useSoftFloat())
    return CSR_PARISC_SoftFloat_SaveList;
  return CSR_PARISC_SaveList;
}

// Under IPRA a local function's callers learn what it clobbers from its
// regmask, which says nothing of registers the caller keeps reserved.  The
// callee must still save %rp, which its own calls overwrite and its return
// reads, and %r3, which a caller may be using as its frame pointer -- the
// registers preserve_none saves, for the same reasons.
const MCPhysReg *
PARISCRegisterInfo::getIPRACSRegs(const MachineFunction *MF) const {
  return CSR_PARISC_PreserveNone_SaveList;
}

const uint32_t *
PARISCRegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                         CallingConv::ID CC) const {
  if (!IsWide && CC == CallingConv::PreserveNone)
    return CSR_PARISC_PreserveNone_Call_RegMask;
  return CSR_PARISC_Call_RegMask;
}

const uint32_t *
PARISCRegisterInfo::getTailCallPreservedMask(CallingConv::ID CC) const {
  if (CC == CallingConv::PreserveNone)
    return CSR_PARISC_PreserveNone_RegMask;
  return CSR_PARISC_RegMask;
}

const uint32_t *PARISCRegisterInfo::getNoPreservedMask() const {
  return CSR_PARISC_NoRegs_RegMask;
}

bool PARISCRegisterInfo::hasReservedSpillSlot(const MachineFunction &MF,
                                              Register Reg,
                                              int &FrameIdx) const {
  // %r2 has a slot in the caller's frame marker, which the ABI keeps for it
  // whether or not this function makes calls.  Millicode branches (a divide)
  // clobber %r2 without being calls.
  MachineFrameInfo &MFI = const_cast<MachineFunction &>(MF).getFrameInfo();
  if (Reg != PARISC::R2)
    return false;
  FrameIdx = IsWide ? MFI.CreateFixedSpillStackObject(8, -16)
                    : MFI.CreateFixedSpillStackObject(4, -20);
  return true;
}

bool PARISCRegisterInfo::isReturnAddressCalleeSave(MCRegister Reg) const {
  return Reg == PARISC::R2;
}

bool PARISCRegisterInfo::isCallerPreservedPhysReg(
    MCRegister PhysReg, const MachineFunction &MF) const {
  if (MF.getSubtarget<PARISCSubtarget>().isWide())
    return PhysReg == PARISC::R27;
  // Outside position-independent code %r19 is an ordinary allocatable register.
  return PhysReg == PARISC::R19 && MF.getTarget().isPositionIndependent();
}

BitVector PARISCRegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  // Reserve through markSuperRegs, not BitVector::set: a register unit counts
  // as reserved only when every super-register of its roots is reserved too,
  // and the GPRs pair up into GR64 tuples.  %r3 in particular is the sub_hi of
  // %r3:%r4, so setting the bit for %r3 alone left its register unit
  // unreserved, LiveIntervals extended that unit to uses, and the frame
  // pointer -- which nothing defines before the prologue is inserted -- ended
  // up with a live segment terminating at a coalesced-away copy.
  // r0 is always zero.
  markSuperRegs(Reserved, PARISC::R0);
  // r1 is used by ADDIL (immediate scratch).
  markSuperRegs(Reserved, PARISC::R1);
  // r2 is the return pointer.
  markSuperRegs(Reserved, PARISC::R2);
  // In narrow position-independent code r19 is the linkage table pointer an
  // import stub sets and the DLT is reached through.  An executable reaches
  // its DLT and its import stubs through %dp instead (the linker rewrites a
  // %r19 base to %dp there, and the AsmPrinter names %dp itself), so r19 is
  // an ordinary caller-saved register, as gcc treats it without -fpic.  r31,
  // the millicode return pointer, is one too: every call and millicode call
  // declares that it clobbers it.  In the wide (64-bit) ABI dp is r27
  // and r19 is an ordinary caller-saved argument register (arg7) -- reserving
  // it there would corrupt the 8th register argument across a call (it is not
  // spilled because the allocator believes r19 holds a stable value).
  if (!MF.getSubtarget<PARISCSubtarget>().isWide() &&
      MF.getTarget().isPositionIndependent())
    markSuperRegs(Reserved, PARISC::R19);
  // r27 is the static link register (callee-saved, used as DP in some ABIs).
  markSuperRegs(Reserved, PARISC::R27);
  // r30 is the stack pointer.
  markSuperRegs(Reserved, PARISC::R30);
  // fr0 is the floating-point status register and fr1-fr3 are the floating-
  // point exception registers; none of them hold data.  Reserve all four (and
  // their 32-bit halves) so the allocator never uses them.  This also
  // keeps them out of debug info, which matters because -- following GCC --
  // they are the only registers with no DWARF number.
  for (MCRegister Reg : {PARISC::FR0, PARISC::FR1, PARISC::FR2, PARISC::FR3})
    markSuperRegs(Reserved, Reg);
  for (MCRegister Reg :
       {PARISC::FR0L, PARISC::FR1L, PARISC::FR2L, PARISC::FR3L})
    markSuperRegs(Reserved, Reg);
  for (MCRegister Reg :
       {PARISC::FR0R, PARISC::FR1R, PARISC::FR2R, PARISC::FR3R})
    markSuperRegs(Reserved, Reg);
  const TargetFrameLowering *TFI = MF.getSubtarget().getFrameLowering();
  if (TFI->hasFP(MF))
    markSuperRegs(Reserved, PARISC::R3);
  assert(checkAllSuperRegsMarked(Reserved));
  return Reserved;
}

bool PARISCRegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                             int SPAdj, unsigned FIOperandNum,
                                             RegScavenger *RS) const {
  MachineInstr &MI = *II;
  MachineFunction &MF = *MI.getMF();
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const PARISCInstrInfo &TII =
      *MF.getSubtarget<PARISCSubtarget>().getInstrInfo();

  int FI = MI.getOperand(FIOperandNum).getIndex();

  // Frame object offset from the incoming SP (bottom of frame for
  // StackGrowsUp).
  int64_t FIOffset = MFI.getObjectOffset(FI);

  const TargetFrameLowering *TFI = MF.getSubtarget().getFrameLowering();
  Register BaseReg;
  int64_t Offset;

  if (FI == MF.getInfo<PARISCMachineFunctionInfo>()->getTransferSlotFI()) {
    // The transfer slot is in the frame marker below the current stack
    // pointer, wherever the frame puts everything else.
    BaseReg = PARISC::R30;
    Offset = -16 + MI.getOperand(FIOperandNum + 1).getImm() + SPAdj;
  } else if (TFI->hasFP(MF)) {
    // Frame pointer (R3) = incoming SP. Objects are at R3 + FIOffset.
    BaseReg = PARISC::R3;
    Offset = FIOffset + MI.getOperand(FIOperandNum + 1).getImm() + SPAdj;
  } else {
    // SP (R30) = incoming_SP + FinalStackSize. Objects at R30 + (FIOffset -
    // FinalStackSize). emitPrologue has already stored the final size,
    // including the ABI callee-scratch reservation, with MFI.setStackSize():
    // PEI inserts the prologue before it replaces frame indices.  Recomputing
    // it here would add that reservation a second time and push every
    // SP-relative access the reservation's size below the frame, into the
    // caller's argument words.
    uint64_t FinalStackSize = MFI.getStackSize();
    BaseReg = PARISC::R30;
    Offset = FIOffset - (int64_t)FinalStackSize +
             MI.getOperand(FIOperandNum + 1).getImm() + SPAdj;
  }

  // PA-RISC FP load/store instructions (FLDWS/FSTWS/FLDDS/FSTDS) use a 5-bit
  // signed displacement, not the 14-bit form used by integer LDW/STW.  Wide,
  // an aligned 14-bit one takes the long forms, as gcc's does; a five-bit one
  // keeps the short form GNU as would pick for it.
  unsigned ShortOpc = 0, LongOpc = 0, Align = 0;
  switch (MI.getOpcode()) {
  case PARISC::FLDWS:
  case PARISC::FLDW:
    ShortOpc = PARISC::FLDWS, LongOpc = PARISC::FLDW, Align = 4;
    break;
  case PARISC::FSTWS:
  case PARISC::FSTW:
    ShortOpc = PARISC::FSTWS, LongOpc = PARISC::FSTW, Align = 4;
    break;
  case PARISC::FLDDS:
  case PARISC::FLDD:
    ShortOpc = PARISC::FLDDS, LongOpc = PARISC::FLDD, Align = 8;
    break;
  case PARISC::FSTDS:
  case PARISC::FSTD:
    ShortOpc = PARISC::FSTDS, LongOpc = PARISC::FSTD, Align = 8;
    break;
  }
  bool IsFPMemInstr = ShortOpc != 0;
  bool LongFP =
      IsFPMemInstr && MF.getSubtarget<PARISCSubtarget>().hasPA20Insns();
  auto SetFPForm = [&](int64_t Off) {
    if (!IsFPMemInstr)
      return;
    MI.setDesc(TII.get(isInt<5>(Off) ? ShortOpc : LongOpc));
  };
  // ldd and std encode their displacement in units of eight bytes.
  bool IsDoubleword =
      MI.getOpcode() == PARISC::LDD || MI.getOpcode() == PARISC::STD;
  // A GR64 pair's pseudo becomes two word accesses, the second four bytes on.
  bool IsPair =
      MI.getOpcode() == PARISC::STW_PAIR || MI.getOpcode() == PARISC::LDW_PAIR;
  auto Fits = [&](int64_t Off) {
    if (IsFPMemInstr)
      return isInt<5>(Off) || (LongFP && isInt<14>(Off) && Off % Align == 0);
    return isInt<14>(Off) && (!IsDoubleword || Off % 8 == 0) &&
           (!IsPair || isInt<14>(Off + 4));
  };

  if (Fits(Offset)) {
    SetFPForm(Offset);
    MI.getOperand(FIOperandNum).ChangeToRegister(BaseReg, false);
    MI.getOperand(FIOperandNum + 1).ChangeToImmediate(Offset);
  } else {
    MachineBasicBlock &MBB = *MI.getParent();
    DebugLoc DL = MI.getDebugLoc();

    if (isInt<14>(Offset)) {
      // An FP access outside simm5, or a doubleword one that is not a
      // multiple of eight.  Materialize the address into R1: ldo
      // Offset(BaseReg), R1
      BuildMI(MBB, II, DL, TII.get(PARISC::LDO), PARISC::R1)
          .addReg(BaseReg)
          .addImm(Offset);
      SetFPForm(0);
      MI.getOperand(FIOperandNum).ChangeToRegister(PARISC::R1, false);
      MI.getOperand(FIOperandNum + 1).ChangeToImmediate(0);
    } else {
      // Large offset: split into ADDIL (Hi*2048 into R1) + Lo remainder.
      int64_t Lo = Offset % 2048;
      if (Lo < -1024)
        Lo += 2048;
      else if (Lo >= 1024)
        Lo -= 2048;
      int64_t Hi = (Offset - Lo) / 2048;

      BuildMI(MBB, II, DL, TII.get(PARISC::ADDIL)).addImm(Hi).addReg(BaseReg);

      if (!Fits(Lo)) {
        // Lo still doesn't fit: fold into R1 with another ldo.
        BuildMI(MBB, II, DL, TII.get(PARISC::LDO), PARISC::R1)
            .addReg(PARISC::R1)
            .addImm(Lo);
        SetFPForm(0);
        MI.getOperand(FIOperandNum).ChangeToRegister(PARISC::R1, false);
        MI.getOperand(FIOperandNum + 1).ChangeToImmediate(0);
      } else {
        SetFPForm(Lo);
        MI.getOperand(FIOperandNum).ChangeToRegister(PARISC::R1, false);
        MI.getOperand(FIOperandNum + 1).ChangeToImmediate(Lo);
      }
    }
  }
  return false;
}

Register PARISCRegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  const TargetFrameLowering *TFI = MF.getSubtarget().getFrameLowering();
  return TFI->hasFP(MF) ? PARISC::R3 : PARISC::R30;
}
