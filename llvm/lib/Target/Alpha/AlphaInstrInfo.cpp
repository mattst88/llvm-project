//===-- AlphaInstrInfo.cpp - Alpha Instruction Information ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "AlphaInstrInfo.h"
#include "Alpha.h"
#include "AlphaMachineFunctionInfo.h"
#include "AlphaSubtarget.h"
#include "MCTargetDesc/AlphaMCTargetDesc.h"
#include "llvm/CodeGen/MachineConstantPool.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineInstrBundle.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/CodeGen/MachineModuleInfo.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCInstBuilder.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Target/TargetMachine.h"

#define GET_INSTRINFO_CTOR_DTOR
#include "AlphaGenInstrInfo.inc"

using namespace llvm;

AlphaInstrInfo::AlphaInstrInfo(const AlphaSubtarget &STI)
    : AlphaGenInstrInfo(STI, RI, Alpha::ADJCALLSTACKDOWN,
                        Alpha::ADJCALLSTACKUP),
      RI() {}

void AlphaInstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                 MachineBasicBlock::iterator MI,
                                 const DebugLoc &DL, Register DestReg,
                                 Register SrcReg, bool KillSrc,
                                 bool RenamableDest, bool RenamableSrc) const {
  if (Alpha::GPRCRegClass.contains(DestReg, SrcReg)) {
    // mov = bis $31, SrcReg, DestReg
    BuildMI(MBB, MI, DL, get(Alpha::BIS), DestReg)
        .addReg(Alpha::R31)
        .addReg(SrcReg, getKillRegState(KillSrc));
    return;
  }
  if (Alpha::FPRCRegClass.contains(DestReg, SrcReg)) {
    // fmov = cpys SrcReg, SrcReg, DestReg
    BuildMI(MBB, MI, DL, get(Alpha::CPYS), DestReg)
        .addReg(SrcReg, getKillRegState(KillSrc))
        .addReg(SrcReg, getKillRegState(KillSrc));
    return;
  }
  llvm_unreachable("Alpha copyPhysReg: unsupported register class");
}

void llvm::addNarrowedMemOperands(MachineInstrBuilder MIB,
                                  const MachineInstr &MI,
                                  MachineMemOperand::Flags Half) {
  MachineFunction &MF = *MIB->getMF();
  for (MachineMemOperand *MMO : MI.memoperands()) {
    auto Flags = (MMO->getFlags() &
                  ~(MachineMemOperand::MOLoad | MachineMemOperand::MOStore)) |
                 Half;
    // A ldq_l/stq_c pair on an already-aligned quadword touches exactly what
    // the pseudo said it did, so it keeps the pseudo's operand and with it the
    // object the access names.  A sub-word or misaligned one does not: the
    // expansion masks the address down to the containing quadword and reads
    // and writes all eight bytes of it.  Copying the pseudo's one-, two- or
    // four-byte size and its unaligned pointer there would claim a narrower
    // access than the one being made, at an address that is not the one
    // touched -- a statement no later pass could act on.  Say the quadword
    // instead, with the pointer unknown, since which object the masked address
    // falls in is not decidable here.
    bool WholeQuadword =
        MMO->getSize() == LocationSize::precise(8) && MMO->getBaseAlign() >= 8;
    MIB.addMemOperand(MF.getMachineMemOperand(
        WholeQuadword ? MMO->getPointerInfo() : MachinePointerInfo(), Flags,
        LocationSize::precise(8), Align(8),
        MMOMetadata(MMO->getAAInfo(), MMO->getRanges(), MMO->getMemCacheHint()),
        MMO->getSyncScopeID(), MMO->getSuccessOrdering(),
        MMO->getFailureOrdering()));
  }
}

// Describe an access to the whole of a stack slot, so that what follows knows
// which object is touched and can tell one slot's traffic from another's.
static MachineMemOperand *getStackSlotMMO(MachineFunction &MF, int FrameIndex,
                                          MachineMemOperand::Flags Flags) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MF.getMachineMemOperand(
      MachinePointerInfo::getFixedStack(MF, FrameIndex), Flags,
      MFI.getObjectSize(FrameIndex), MFI.getObjectAlign(FrameIndex));
}

void AlphaInstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MBBI, Register SrcReg,
    bool isKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    MachineInstr::MIFlag Flags) const {
  DebugLoc DL = MBBI != MBB.end() ? MBBI->getDebugLoc() : DebugLoc();
  unsigned Opc =
      Alpha::GPRCRegClass.hasSubClassEq(RC) ? Alpha::STQ : Alpha::STT;
  MachineFunction &MF = *MBB.getParent();
  BuildMI(MBB, MBBI, DL, get(Opc))
      .addReg(SrcReg, getKillRegState(isKill))
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addMemOperand(
          getStackSlotMMO(MF, FrameIndex, MachineMemOperand::MOStore))
      .setMIFlag(Flags);
}

void AlphaInstrInfo::loadRegFromStackSlot(MachineBasicBlock &MBB,
                                          MachineBasicBlock::iterator MBBI,
                                          Register DestReg, int FrameIndex,
                                          const TargetRegisterClass *RC,
                                          Register VReg, unsigned SubReg,
                                          MachineInstr::MIFlag Flags) const {
  DebugLoc DL = MBBI != MBB.end() ? MBBI->getDebugLoc() : DebugLoc();
  unsigned Opc =
      Alpha::GPRCRegClass.hasSubClassEq(RC) ? Alpha::LDQ : Alpha::LDT;
  MachineFunction &MF = *MBB.getParent();
  BuildMI(MBB, MBBI, DL, get(Opc), DestReg)
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addMemOperand(getStackSlotMMO(MF, FrameIndex, MachineMemOperand::MOLoad))
      .setMIFlag(Flags);
}

// A whole register to or from a stack slot: what storeRegToStackSlot and
// loadRegFromStackSlot build.  Telling the generic passes which instructions
// these are lets them see a reload and a spill as the same slot's value: the
// inline spiller then leaves out a spill of a value just reloaded from its own
// slot, and stack slot coloring drops one that follows its reload.
static bool isWholeSlotAccess(const MachineInstr &MI, int &FrameIndex) {
  if (MI.getNumOperands() < 3 || !MI.getOperand(1).isFI() ||
      !MI.getOperand(2).isImm() || MI.getOperand(2).getImm() != 0)
    return false;
  FrameIndex = MI.getOperand(1).getIndex();
  return true;
}

Register AlphaInstrInfo::isLoadFromStackSlot(const MachineInstr &MI,
                                             int &FrameIndex) const {
  TypeSize Dummy = TypeSize::getZero();
  return isLoadFromStackSlot(MI, FrameIndex, Dummy);
}

Register AlphaInstrInfo::isLoadFromStackSlot(const MachineInstr &MI,
                                             int &FrameIndex,
                                             TypeSize &MemBytes) const {
  switch (MI.getOpcode()) {
  case Alpha::LDQ:
  case Alpha::LDT:
    if (isWholeSlotAccess(MI, FrameIndex)) {
      MemBytes = TypeSize::getFixed(8);
      return MI.getOperand(0).getReg();
    }
    break;
  default:
    break;
  }
  return Register();
}

Register AlphaInstrInfo::isStoreToStackSlot(const MachineInstr &MI,
                                            int &FrameIndex) const {
  TypeSize Dummy = TypeSize::getZero();
  return isStoreToStackSlot(MI, FrameIndex, Dummy);
}

Register AlphaInstrInfo::isStoreToStackSlot(const MachineInstr &MI,
                                            int &FrameIndex,
                                            TypeSize &MemBytes) const {
  switch (MI.getOpcode()) {
  case Alpha::STQ:
  case Alpha::STT:
    if (isWholeSlotAccess(MI, FrameIndex)) {
      MemBytes = TypeSize::getFixed(8);
      return MI.getOperand(0).getReg();
    }
    break;
  default:
    break;
  }
  return Register();
}

//===----------------------------------------------------------------------===//
// Branch analysis.
//===----------------------------------------------------------------------===//

// The conditional branches test a single register against zero.  Cond is
// { branch opcode, tested register }.
static bool isCondBranchOpcode(unsigned Opc) {
  switch (Opc) {
  case Alpha::BEQ:
  case Alpha::BNE:
  case Alpha::BLT:
  case Alpha::BLE:
  case Alpha::BGT:
  case Alpha::BGE:
  case Alpha::BLBC:
  case Alpha::BLBS:
  // The tested register is an FP one for these, which changes nothing here:
  // Cond carries it as a plain operand.  Only the equality pair appears, since
  // selection tests a compare result that is either 2.0 or 0.0.
  case Alpha::FBEQ:
  case Alpha::FBNE:
    return true;
  default:
    return false;
  }
}

// The opcode that branches on the opposite condition, or 0 if none.
static unsigned getReversedBranchOpcode(unsigned Opc) {
  switch (Opc) {
  case Alpha::BEQ:
    return Alpha::BNE;
  case Alpha::BNE:
    return Alpha::BEQ;
  case Alpha::BLT:
    return Alpha::BGE;
  case Alpha::BGE:
    return Alpha::BLT;
  case Alpha::BLE:
    return Alpha::BGT;
  case Alpha::BGT:
    return Alpha::BLE;
  case Alpha::BLBC:
    return Alpha::BLBS;
  case Alpha::BLBS:
    return Alpha::BLBC;
  // Reversing an FP equality test is exact: a value either is zero or is not.
  // The relational fb* branches are deliberately absent, since reversing one of
  // those would only be valid for an operand known not to be NaN.
  case Alpha::FBEQ:
    return Alpha::FBNE;
  case Alpha::FBNE:
    return Alpha::FBEQ;
  default:
    return 0;
  }
}

bool AlphaInstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                   MachineBasicBlock *&TBB,
                                   MachineBasicBlock *&FBB,
                                   SmallVectorImpl<MachineOperand> &Cond,
                                   bool AllowModify) const {
  MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
  if (I == MBB.end() || !isUnpredicatedTerminator(*I))
    return false; // Falls through, no terminators to analyze.

  // An unconditional branch to the layout successor is redundant; dropping it
  // is what lets a caller that asked for it see through to the fallthrough.
  if (AllowModify) {
    while (I != MBB.end() && I->getOpcode() == Alpha::BR &&
           MBB.isLayoutSuccessor(I->getOperand(0).getMBB())) {
      I->eraseFromParent();
      I = MBB.getLastNonDebugInstr();
      if (I == MBB.end() || !isUnpredicatedTerminator(*I))
        return false;
    }
  }

  MachineInstr *LastInst = &*I;
  unsigned LastOpc = LastInst->getOpcode();

  bool HasSecond = I != MBB.begin() && isUnpredicatedTerminator(*std::prev(I));
  MachineInstr *SecondLast = HasSecond ? &*std::prev(I) : nullptr;

  if (!HasSecond) {
    if (LastOpc == Alpha::BR) {
      TBB = LastInst->getOperand(0).getMBB();
      return false;
    }
    if (isCondBranchOpcode(LastOpc)) {
      TBB = LastInst->getOperand(1).getMBB();
      Cond.push_back(MachineOperand::CreateImm(LastOpc));
      Cond.push_back(LastInst->getOperand(0));
      return false;
    }
    return true; // Indirect or otherwise unanalyzable.
  }

  if (isCondBranchOpcode(SecondLast->getOpcode()) && LastOpc == Alpha::BR) {
    // Only if there is no third one.  A block ending beq / bne / br is not a
    // two-way block: reporting it as one loses the first branch's edge, since
    // removeBranch erases at most two and insertBranch then puts back two.
    MachineBasicBlock::iterator Second = std::prev(I);
    if (Second != MBB.begin() && isUnpredicatedTerminator(*std::prev(Second)))
      return true;
    TBB = SecondLast->getOperand(1).getMBB();
    Cond.push_back(MachineOperand::CreateImm(SecondLast->getOpcode()));
    Cond.push_back(SecondLast->getOperand(0));
    FBB = LastInst->getOperand(0).getMBB();
    return false;
  }

  return true;
}

unsigned AlphaInstrInfo::removeBranch(MachineBasicBlock &MBB,
                                      int *BytesRemoved) const {
  if (BytesRemoved)
    *BytesRemoved = 0;
  MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
  unsigned Count = 0;
  while (I != MBB.end() && Count < 2) {
    unsigned Opc = I->getOpcode();
    if (Opc != Alpha::BR && !isCondBranchOpcode(Opc))
      break;
    I->eraseFromParent();
    if (BytesRemoved)
      *BytesRemoved += 4;
    ++Count;
    I = MBB.getLastNonDebugInstr();
  }
  return Count;
}

unsigned AlphaInstrInfo::insertBranch(
    MachineBasicBlock &MBB, MachineBasicBlock *TBB, MachineBasicBlock *FBB,
    ArrayRef<MachineOperand> Cond, const DebugLoc &DL, int *BytesAdded) const {
  if (BytesAdded)
    *BytesAdded = 0;
  assert(TBB && "insertBranch must not be told to insert a fallthrough");
  assert((Cond.size() == 2 || Cond.empty()) &&
         "Alpha branch conditions have one opcode and one register");

  // Unconditional branch.
  if (Cond.empty()) {
    assert(!FBB && "Unconditional branch has no false target");
    BuildMI(&MBB, DL, get(Alpha::BR)).addMBB(TBB);
    if (BytesAdded)
      *BytesAdded += 4;
    return 1;
  }

  // Conditional branch: Cond = { opcode, register }.
  unsigned Opc = Cond[0].getImm();
  BuildMI(&MBB, DL, get(Opc)).add(Cond[1]).addMBB(TBB);
  if (BytesAdded)
    *BytesAdded += 4;
  if (!FBB)
    return 1;

  BuildMI(&MBB, DL, get(Alpha::BR)).addMBB(FBB);
  if (BytesAdded)
    *BytesAdded += 4;
  return 2;
}

bool AlphaInstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  assert(Cond.size() == 2 && "Invalid Alpha branch condition");
  unsigned Rev = getReversedBranchOpcode(Cond[0].getImm());
  if (!Rev)
    return true;
  Cond[0].setImm(Rev);
  return false;
}

// The high half of a constant-pool address: ldah from $29.
static bool isGpRelHighOfConstant(const MachineInstr &MI) {
  return MI.getOpcode() == Alpha::LDAHg && MI.getOperand(1).isCPI() &&
         MI.getOperand(2).isReg() && MI.getOperand(2).getReg() == Alpha::R29;
}

// The generic test refuses a read of any physical register that something in
// the function defines, and $29 is defined by every call's gp reload.  But a
// call that clobbers it reloads it in its own expansion, and the prologue sets
// it up after register allocation, so at any point in the body it holds the
// same value (isCallerPreservedPhysReg says the same to MachineLICM).  Without
// this the ldah is neither rematerializable nor costly enough to hoist, and
// MachineLICM keeps it -- and the constant-pool load built on it -- in a loop
// as soon as integer register pressure rises.
//
// Only a constant-pool address says so: what it feeds is a load of a
// constant, usually a floating-point one, so hoisting the pair costs an
// integer register for the ldah alone.  A global's address is finished by an
// lda that cannot be rematerialized once the ldah's result is dead, and
// hoisted out of a loop under pressure the address is spilled and reloaded.
bool AlphaInstrInfo::isReMaterializableImpl(const MachineInstr &MI) const {
  if (isGpRelHighOfConstant(MI) || MI.getOpcode() == Alpha::LDAgp)
    return true;
  if (MI.getOpcode() == Alpha::LDQl)
    return MI.isDereferenceableInvariantLoad();
  return TargetInstrInfo::isReMaterializableImpl(MI);
}

// The implicit $29 of a GOT load or of a whole GP-relative address: as for the
// constant-pool ldah above, $29 holds the same value at every point of the
// body, so the allocator may recompute either at a use rather than keep it in
// a callee-saved register or spill it.
bool AlphaInstrInfo::isIgnorableUse(const MachineInstr &MI,
                                    unsigned OpIdx) const {
  if (MI.getOperand(OpIdx).getReg() != Alpha::R29)
    return false;
  switch (MI.getOpcode()) {
  case Alpha::LDAgp:
    return true;
  case Alpha::LDQl:
    return MI.isDereferenceableInvariantLoad();
  default:
    return false;
  }
}

static cl::opt<bool> TailMergeComputedGoto(
    "alpha-tail-merge-computed-goto", cl::Hidden, cl::init(false),
    cl::desc("Tail merge in functions that take the address of a block"));

// A computed-goto interpreter (CPython's eval loop) ends every handler in the
// same few instructions that fetch the next opcode and jump through the
// table.  Tail duplication gives each handler its own copy, and tail merging
// would fold them back into a few shared jmps, each of which the line
// predictor then mispredicts whenever its handlers' successors differ.
unsigned AlphaInstrInfo::getTailMergeSize(const MachineFunction &MF) const {
  if (!TailMergeComputedGoto && any_of(MF, [](const MachineBasicBlock &MBB) {
        return MBB.isIRBlockAddressTaken();
      }))
    return std::numeric_limits<unsigned>::max();
  return TargetInstrInfo::getTailMergeSize(MF);
}

unsigned AlphaInstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  if (MI.isBundle()) {
    // The header itself assembles to nothing; the size is what the instructions
    // held inside it come to.
    unsigned Size = 0;
    for (auto I = std::next(MI.getIterator()), E = MI.getParent()->instr_end();
         I != E && I->isInsideBundle(); ++I)
      Size += getInstSizeInBytes(*I);
    return Size;
  }
  if (MI.isInlineAsm()) {
    const MachineFunction &MF = *MI.getParent()->getParent();
    const char *AsmStr = MI.getOperand(0).getSymbolName();
    return getInlineAsmLength(AsmStr, MF.getTarget().getMCAsmInfo());
  }
  if (MI.getOpcode() == TargetOpcode::PATCHABLE_FUNCTION_ENTER)
    return 4 * MI.getMF()->getFunction().getFnAttributeAsParsedInteger(
                   "patchable-function-entry");
  return MI.getDesc().getSize();
}

TargetInstrInfo::InstSizeVerifyMode
AlphaInstrInfo::getInstSizeVerifyMode(const MachineInstr &MI) const {
  // The NOPs of PATCHABLE_FUNCTION_ENTER, whose size counts them, are printed
  // after the gp prologue that follows it.
  if (MI.getMF()->getFunction().hasFnAttribute("patchable-function-entry"))
    return InstSizeVerifyMode::NoVerify;
  return TargetInstrInfo::getInstSizeVerifyMode(MI);
}

MCInst AlphaInstrInfo::getNop() const { return MCInstBuilder(Alpha::NOP); }

// See the comment on the declaration in AlphaInstrInfo.h.
int64_t llvm::emitHighDisp(MachineBasicBlock &MBB,
                           MachineBasicBlock::iterator MBBI, const DebugLoc &DL,
                           const AlphaInstrInfo &TII, Register Scratch,
                           Register Base, int64_t Offset,
                           MachineInstr::MIFlag Flag) {
  int64_t Lo = (int16_t)Offset;
  int64_t Hi = (Offset - Lo) >> 16;
  if (isInt<16>(Hi)) {
    BuildMI(MBB, MBBI, DL, TII.get(Alpha::LDAH), Scratch)
        .addImm(Hi)
        .addReg(Base)
        .setMIFlag(Flag);
  } else {
    BuildMI(MBB, MBBI, DL, TII.get(Alpha::LDAH), Scratch)
        .addImm(Hi / 2)
        .addReg(Base)
        .setMIFlag(Flag);
    BuildMI(MBB, MBBI, DL, TII.get(Alpha::LDAH), Scratch)
        .addImm(Hi / 2)
        .addReg(Scratch)
        .setMIFlag(Flag);
  }
  return Lo;
}

// Replace MI with the instructions built ahead of it, First up to End, held
// together in a bundle so nothing can be scheduled between them.
static bool bundleExpansion(MachineBasicBlock &MBB, MachineInstr &MI,
                            const MachineInstrBuilder &First,
                            MachineBasicBlock::iterator End) {
  MBB.erase(MI);
  finalizeBundle(MBB, First->getIterator(), End.getInstrIterator());
  return true;
}

bool AlphaInstrInfo::expandPostRAPseudo(MachineInstr &MI) const {
  unsigned Opc = MI.getOpcode();

  if (Opc == TargetOpcode::LOAD_STACK_GUARD) {
    MachineBasicBlock &MBB = *MI.getParent();
    DebugLoc DL = MI.getDebugLoc();
    Register Dst = MI.getOperand(0).getReg();
    const auto *GV = cast<GlobalValue>((*MI.memoperands_begin())->getValue());
    if (isAlphaGOTPooled(*GV,
                         MBB.getParent()->getSubtarget<AlphaSubtarget>())) {
      const GlobalVariable *Entry = getAlphaGOTPoolEntry(*GV);
      BuildMI(MBB, MI, DL, get(Alpha::LDAHg), Dst)
          .addGlobalAddress(Entry)
          .addReg(Alpha::R29);
      BuildMI(MBB, MI, DL, get(Alpha::LDQg), Dst)
          .addGlobalAddress(Entry)
          .addReg(Dst, RegState::Kill);
    } else {
      BuildMI(MBB, MI, DL, get(Alpha::LDQl), Dst).addGlobalAddress(GV);
    }
    BuildMI(MBB, MI, DL, get(Alpha::LDQ), Dst)
        .addReg(Dst, RegState::Kill)
        .addImm(0)
        .cloneMemRefs(MI);
    MI.eraseFromParent();
    return true;
  }

  if (Opc == Alpha::EH_SJLJ_LONGJMP) {
    MachineBasicBlock &MBB = *MI.getParent();
    DebugLoc DL = MI.getDebugLoc();
    // Jump through $27, as gcc does: the code gcc generates to receive a
    // longjmp computes its global pointer from there.
    BuildMI(MBB, MI, DL, get(Alpha::LDQ), Alpha::R27)
        .addReg(Alpha::R16)
        .addImm(AlphaSjLj::ResumeOffset);
    BuildMI(MBB, MI, DL, get(Alpha::LDQ), Alpha::R15)
        .addReg(Alpha::R16)
        .addImm(AlphaSjLj::FPOffset);
    BuildMI(MBB, MI, DL, get(Alpha::LDQ), Alpha::R30)
        .addReg(Alpha::R16, RegState::Kill)
        .addImm(AlphaSjLj::SPOffset);
    BuildMI(MBB, MI, DL, get(Alpha::JMP))
        .addReg(Alpha::R27, RegState::Kill)
        .addReg(Alpha::R15, RegState::Implicit)
        .addReg(Alpha::R30, RegState::Implicit);
    MI.eraseFromParent();
    return true;
  }

  if (Opc == Alpha::LDAgp) {
    MachineBasicBlock &MBB = *MI.getParent();
    DebugLoc DL = MI.getDebugLoc();
    Register Dst = MI.getOperand(0).getReg();
    const MachineOperand &Sym = MI.getOperand(1);
    BuildMI(MBB, MI, DL, get(Alpha::LDAHg), Dst).add(Sym).addReg(Alpha::R29);
    BuildMI(MBB, MI, DL, get(Alpha::LDAg), Dst)
        .add(Sym)
        .addReg(Dst, RegState::Kill);
    MI.eraseFromParent();
    return true;
  }

  if (Opc == Alpha::LDIMM) {
    MachineBasicBlock &MBB = *MI.getParent();
    DebugLoc DL = MI.getDebugLoc();
    Register Dst = MI.getOperand(0).getReg();
    SmallVector<Alpha::ConstantStep, 3> Steps;
    bool Cheap =
        Alpha::buildCheapConstantSteps(MI.getOperand(1).getImm(), 3, Steps);
    assert(Cheap && "LDIMM of a constant with no short sequence");
    (void)Cheap;
    Register Cur = Alpha::R31;
    for (const Alpha::ConstantStep &S : Steps) {
      MachineInstrBuilder B = BuildMI(MBB, MI, DL, get(S.Opc), Dst);
      RegState CurState =
          Cur == Alpha::R31 ? RegState::NoFlags : RegState::Kill;
      if (S.Opc == Alpha::ORNOT)
        B.addReg(Alpha::R31).addReg(Cur, CurState);
      else if (Alpha::takesRegisterFirst(S.Opc))
        B.addReg(Cur, CurState).addImm(S.Imm);
      else
        B.addImm(S.Imm).addReg(Cur, CurState);
      Cur = Dst;
    }
    MI.eraseFromParent();
    return true;
  }

  if (Opc == Alpha::RMW_USTORE) {
    // A misaligned store: read the one or two quadwords the field falls in,
    // splice the field into them and write them back.  Both reads come before
    // either write, so a field that spans two quadwords is written correctly
    // whichever way round they are; keeping the whole sequence together is what
    // stops another store to the same quadword from being lost.
    MachineBasicBlock &MBB = *MI.getParent();
    MachineBasicBlock::iterator End = std::next(MI.getIterator());
    DebugLoc DL = MI.getDebugLoc();
    Register Lo = MI.getOperand(0).getReg();
    Register Hi = MI.getOperand(1).getReg();
    Register Ins = MI.getOperand(2).getReg();
    Register Val = MI.getOperand(3).getReg();
    Register Addr = MI.getOperand(4).getReg();
    int64_t Disp = MI.getOperand(5).getImm();
    int64_t Bytes = MI.getOperand(6).getImm();

    Alpha::FieldOps Ops = Alpha::getFieldOps(Bytes);
    unsigned InsL = Ops.InsL, InsH = Ops.InsH;
    unsigned MskL = Ops.MskL, MskH = Ops.MskH;

    // The quadwords holding the first and the last byte of the field; the
    // displacement is a multiple of eight, so the masks and inserts below find
    // the field's place in them from Addr alone.
    MachineInstrBuilder First =
        BuildMI(MBB, MI, DL, get(Alpha::LDQ_Um), Lo).addReg(Addr).addImm(Disp);
    addNarrowedMemOperands(First, MI, MachineMemOperand::MOLoad);
    addNarrowedMemOperands(BuildMI(MBB, MI, DL, get(Alpha::LDQ_Um), Hi)
                               .addReg(Addr)
                               .addImm(Disp + Bytes - 1),
                           MI, MachineMemOperand::MOLoad);

    // The high quadword first: when the field does not cross a boundary the
    // two are the same quadword, and the high half is then empty, so writing it
    // first leaves the low half's write-back as the one that counts.
    BuildMI(MBB, MI, DL, get(MskH), Hi).addReg(Hi).addReg(Addr);
    // Clearing the field is all that storing a zero takes.
    if (Val != Alpha::R31) {
      BuildMI(MBB, MI, DL, get(InsH), Ins).addReg(Val).addReg(Addr);
      BuildMI(MBB, MI, DL, get(Alpha::BIS), Hi).addReg(Hi).addReg(Ins);
    }
    addNarrowedMemOperands(BuildMI(MBB, MI, DL, get(Alpha::STQ_Um))
                               .addReg(Hi)
                               .addReg(Addr)
                               .addImm(Disp + Bytes - 1),
                           MI, MachineMemOperand::MOStore);

    BuildMI(MBB, MI, DL, get(MskL), Lo).addReg(Lo).addReg(Addr);
    if (Val != Alpha::R31) {
      BuildMI(MBB, MI, DL, get(InsL), Ins).addReg(Val).addReg(Addr);
      BuildMI(MBB, MI, DL, get(Alpha::BIS), Lo).addReg(Lo).addReg(Ins);
    }
    addNarrowedMemOperands(BuildMI(MBB, MI, DL, get(Alpha::STQ_Um))
                               .addReg(Lo)
                               .addReg(Addr)
                               .addImm(Disp),
                           MI, MachineMemOperand::MOStore);

    return bundleExpansion(MBB, MI, First, End);
  }

  if (Opc == Alpha::RMW_USTORE16) {
    // Two misaligned quadwords, the second eight bytes after the first: they
    // span three quadwords, of which only the two at the ends hold bytes
    // outside the field.  Read those two, then write from the high end down,
    // as above -- when the field is aligned, the high quadword is the middle
    // one and its write-back is the one replaced.
    MachineBasicBlock &MBB = *MI.getParent();
    MachineBasicBlock::iterator End = std::next(MI.getIterator());
    DebugLoc DL = MI.getDebugLoc();
    Register Lo = MI.getOperand(0).getReg();
    Register Hi = MI.getOperand(1).getReg();
    Register Ins = MI.getOperand(2).getReg();
    Register ValLo = MI.getOperand(3).getReg();
    Register ValHi = MI.getOperand(4).getReg();
    Register Addr = MI.getOperand(5).getReg();
    int64_t Disp = MI.getOperand(6).getImm();

    auto StqU = [&](Register Val, int64_t Off) {
      addNarrowedMemOperands(BuildMI(MBB, MI, DL, get(Alpha::STQ_Um))
                                 .addReg(Val)
                                 .addReg(Addr)
                                 .addImm(Off),
                             MI, MachineMemOperand::MOStore);
    };
    MachineInstrBuilder First =
        BuildMI(MBB, MI, DL, get(Alpha::LDQ_Um), Lo).addReg(Addr).addImm(Disp);
    addNarrowedMemOperands(First, MI, MachineMemOperand::MOLoad);
    addNarrowedMemOperands(BuildMI(MBB, MI, DL, get(Alpha::LDQ_Um), Hi)
                               .addReg(Addr)
                               .addImm(Disp + 15),
                           MI, MachineMemOperand::MOLoad);

    BuildMI(MBB, MI, DL, get(Alpha::MSKQH), Hi).addReg(Hi).addReg(Addr);
    // As above, a zero needs no more than the masks.
    if (ValHi != Alpha::R31) {
      BuildMI(MBB, MI, DL, get(Alpha::INSQH), Ins).addReg(ValHi).addReg(Addr);
      BuildMI(MBB, MI, DL, get(Alpha::BIS), Hi).addReg(Hi).addReg(Ins);
    }
    StqU(Hi, Disp + 15);

    Register Mid = Alpha::R31;
    if (ValLo != Alpha::R31) {
      BuildMI(MBB, MI, DL, get(Alpha::INSQH), Ins).addReg(ValLo).addReg(Addr);
      Mid = Ins;
    }
    if (ValHi != Alpha::R31) {
      BuildMI(MBB, MI, DL, get(Alpha::INSQL), Hi).addReg(ValHi).addReg(Addr);
      if (Mid == Ins)
        BuildMI(MBB, MI, DL, get(Alpha::BIS), Hi).addReg(Hi).addReg(Ins);
      Mid = Hi;
    }
    StqU(Mid, Disp + 8);

    BuildMI(MBB, MI, DL, get(Alpha::MSKQL), Lo).addReg(Lo).addReg(Addr);
    if (ValLo != Alpha::R31) {
      BuildMI(MBB, MI, DL, get(Alpha::INSQL), Ins).addReg(ValLo).addReg(Addr);
      BuildMI(MBB, MI, DL, get(Alpha::BIS), Lo).addReg(Lo).addReg(Ins);
    }
    StqU(Lo, Disp);

    return bundleExpansion(MBB, MI, First, End);
  }

  if (Opc != Alpha::RMW_STOREI8 && Opc != Alpha::RMW_STOREI16)
    return false;

  // Update one field of the quadword holding it, in place.  Nothing may land
  // between the load and the store -- an update of another field of the same
  // quadword would be read before this one wrote it and then write the stale
  // copy back -- so the expansion goes into a bundle.  This pass runs before
  // the post-RA scheduler, not after it, so being a single instruction until
  // now is not by itself enough.
  bool IsByte = Opc == Alpha::RMW_STOREI8;
  MachineBasicBlock &MBB = *MI.getParent();
  MachineBasicBlock::iterator End = std::next(MI.getIterator());
  DebugLoc DL = MI.getDebugLoc();
  Register Tmp = MI.getOperand(0).getReg();
  Register Ins = MI.getOperand(1).getReg();
  Register Val = MI.getOperand(2).getReg();
  Register Addr = MI.getOperand(3).getReg();

  MachineInstrBuilder First =
      BuildMI(MBB, MI, DL, get(Alpha::LDQ_U), Tmp).addReg(Addr);
  addNarrowedMemOperands(First, MI, MachineMemOperand::MOLoad);
  BuildMI(MBB, MI, DL, get(IsByte ? Alpha::MSKBL : Alpha::MSKWL), Tmp)
      .addReg(Tmp)
      .addReg(Addr);
  BuildMI(MBB, MI, DL, get(IsByte ? Alpha::INSBL : Alpha::INSWL), Ins)
      .addReg(Val)
      .addReg(Addr);
  BuildMI(MBB, MI, DL, get(Alpha::BIS), Tmp).addReg(Tmp).addReg(Ins);
  addNarrowedMemOperands(
      BuildMI(MBB, MI, DL, get(Alpha::STQ_U)).addReg(Tmp).addReg(Addr), MI,
      MachineMemOperand::MOStore);

  return bundleExpansion(MBB, MI, First, End);
}

bool AlphaInstrInfo::isSchedulingBoundary(const MachineInstr &MI,
                                          const MachineBasicBlock *MBB,
                                          const MachineFunction &MF) const {
  // Keep the entry ldgp pinned: its !gpdisp relocation resolves relative to the
  // ldah's own address, which only equals the incoming procedure value ($27)
  // when the ldgp is the first instruction, so nothing may move ahead of it.
  if (MI.getOpcode() == Alpha::LDGP || MI.getOpcode() == Alpha::LDGPsplit)
    return true;
  return TargetInstrInfo::isSchedulingBoundary(MI, MBB, MF);
}

MachineBasicBlock *
AlphaInstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  for (const MachineOperand &MO : MI.operands())
    if (MO.isMBB())
      return MO.getMBB();
  return nullptr;
}

bool AlphaInstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                           int64_t BrOffset) const {
  // All branches carry a 21-bit signed displacement in 4-byte instruction
  // units, so the byte offset reaches +/- 4 MiB.
  return isInt<23>(BrOffset);
}

void AlphaInstrInfo::insertIndirectBranch(MachineBasicBlock &MBB,
                                          MachineBasicBlock &NewDestBB,
                                          MachineBasicBlock &RestoreBB,
                                          const DebugLoc &DL, int64_t BrOffset,
                                          RegScavenger *RS) const {
  // The destination is too far for a branch, so form its address gp-relatively
  // into the assembler scratch $28 (reserved, so nothing needs to be scavenged)
  // and jump through it: ldah !gprelhigh then lda !gprellow of the block
  // symbol.
  MachineFunction &MF = *MBB.getParent();
  BuildMI(MBB, MBB.end(), DL, get(Alpha::LDAHg), Alpha::R28)
      .addMBB(&NewDestBB)
      .addReg(Alpha::R29);
  BuildMI(MBB, MBB.end(), DL, get(Alpha::LDAg), Alpha::R28)
      .addMBB(&NewDestBB)
      .addReg(Alpha::R28);
  BuildMI(MBB, MBB.end(), DL, get(Alpha::JMP)).addReg(Alpha::R28);

  // Forming a gp-relative address needs the global pointer, and this runs after
  // the prologue that would establish it: asking for one here is too late.  The
  // guarantee that one is there comes from determineCalleeSaves, which requests
  // it for any function whose code approaches the branch range.
  assert(MF.getInfo<AlphaMachineFunctionInfo>()->usesGP() &&
         "relaxed branch has no global pointer to form its target with");
  (void)MF;
}

bool AlphaInstrInfo::isAssociativeAndCommutative(const MachineInstr &Inst,
                                                 bool Invert) const {
  // The inverse (subtract) forms are not modeled for reassociation.
  if (Invert)
    return false;
  switch (Inst.getOpcode()) {
  // 64-bit integer add, multiply and the bitwise operations are associative
  // and commutative.
  case Alpha::ADDQ:
  case Alpha::MULQ:
  case Alpha::AND:
  case Alpha::BIS:
  case Alpha::XOR:
    return true;
  // Floating-point add and multiply reassociate only when the fast-math flags
  // permit reordering and sign-of-zero changes.
  case Alpha::ADDS:
  case Alpha::ADDT:
  case Alpha::MULS:
  case Alpha::MULT:
    return Inst.getFlag(MachineInstr::MIFlag::FmReassoc) &&
           Inst.getFlag(MachineInstr::MIFlag::FmNsz);
  default:
    return false;
  }
}

//===----------------------------------------------------------------------===//
// Machine outlining.
//===----------------------------------------------------------------------===//

namespace {
// The single outlining construction this target uses: call the outlined
// function with a bsr, which saves the return address in $23 (a caller-saved
// temporary), and end it with a jump back through $23.
enum MachineOutlinerClass { MachineOutlinerDefault };
} // namespace

bool AlphaInstrInfo::shouldOutlineFromFunctionByDefault(
    MachineFunction &MF) const {
  return MF.getFunction().hasMinSize();
}

// The outlined call is a bsr, whose displacement reaches +/-4 MiB.  Nothing
// relaxes it -- BranchRelaxation runs in addPreEmitPass and the outliner runs
// after that -- so a module whose text approaches that size can produce a call
// that does not reach.  That is an assembler error rather than a wrong answer
// (AlphaAsmBackend reports "branch target out of range"), but failing to
// assemble is not an acceptable outcome for a size optimization, so stop
// outlining before it can happen.  The default leaves a megabyte of margin for
// what the estimate below cannot see.
static cl::opt<uint64_t> OutlinerMaxTextSize(
    "alpha-outliner-max-text-size", cl::Hidden, cl::init(3 << 20),
    cl::desc("Do not outline once the module's text is estimated to exceed "
             "this many bytes, since the outlined call is a bsr"));

// Add up what the functions already through codegen will emit.  Inline
// assembly is guessed at rather than measured, which is the one thing that can
// make this an underestimate, and is why the limit is not the hardware's.
uint64_t AlphaInstrInfo::getModuleTextSizeEstimate(
    const Module &M,
    function_ref<MachineFunction *(const Function &)> GetMF) const {
  if (TextSizeModule == &M)
    return TextSizeEstimate;

  uint64_t Size = 0;
  for (const Function &F : M)
    if (MachineFunction *MF = GetMF(F))
      for (const MachineBasicBlock &MBB : *MF)
        for (const MachineInstr &MI : MBB)
          Size += getInstSizeInBytes(MI);

  TextSizeModule = &M;
  TextSizeEstimate = Size;
  return Size;
}

// Whether GNU ld's default linker script gathers an input section named Sec
// ahead of the ordinary text.  The script's .text output section starts
//
//   *(.text.unlikely .text.*_unlikely .text.unlikely.*)
//   *(.text.exit .text.exit.*)
//   *(.text.startup .text.startup.*)
//   *(.text.hot .text.hot.*)
//   *(SORT(.text.sorted.*))
//   *(.text .stub .text.* .gnu.linkonce.t.*)
//
// and each of the first five lines collects its sections from every input
// object before the last line places any.
static bool isGatheredAheadOfText(StringRef Sec) {
  if (!Sec.consume_front(".text."))
    return false;
  if (Sec.ends_with("_unlikely") || Sec.starts_with("sorted."))
    return true;
  for (StringRef Group : {"unlikely", "exit", "startup", "hot"}) {
    StringRef Rest = Sec;
    if (Rest.consume_front(Group) && (Rest.empty() || Rest.starts_with(".")))
      return true;
  }
  return false;
}

bool AlphaInstrInfo::isFunctionSafeToOutlineFrom(
    MachineFunction &MF, bool OutlineFromLinkOnceODRs) const {
  const Function &F = MF.getFunction();
  // A linkonce_odr function may be deduplicated by the linker; don't outline
  // from it unless asked.  A function pinned to a section could expect all its
  // code to stay there.
  if (!OutlineFromLinkOnceODRs && F.hasLinkOnceODRLinkage())
    return false;
  if (F.hasSection())
    return false;

  // The module text size limit keeps a bsr in range only while the caller and
  // the outlined function stay together.  The outlined function goes in .text,
  // or .text.OUTLINED_FUNCTION_N, which the linker places with the rest of this
  // object's ordinary text.  A cold function goes in .text.unlikely, and the
  // linker moves that ahead of every object's ordinary text, so in a large
  // link it can land well beyond a bsr's 4 MiB of the function it calls: that
  // happened to rustc's cold minsize functions linking librustc_driver.so.
  // Build the name TargetLoweringObjectFileELF will give the function, and
  // refuse any the linker moves.
  const TargetMachine &TM = MF.getTarget();
  SmallString<128> Sec(".text");
  if (std::optional<StringRef> Prefix = F.getSectionPrefix())
    Sec += ("." + *Prefix + ".").str();
  if (TM.getFunctionSections() && TM.getUniqueSectionNames()) {
    if (!Sec.ends_with("."))
      Sec += ".";
    Sec += F.getName();
  }
  return !isGatheredAheadOfText(Sec);
}

std::optional<std::unique_ptr<outliner::OutlinedFunction>>
AlphaInstrInfo::getOutliningCandidateInfo(
    std::vector<outliner::Candidate> &RepeatedSequenceLocs,
    unsigned MinRepeats) const {
  const TargetRegisterInfo &TRI =
      *RepeatedSequenceLocs[0].getMF()->getSubtarget().getRegisterInfo();

  // The outlined function is entered with a bsr that overwrites $23, so drop
  // any candidate where $23 is live across the call site.
  llvm::erase_if(RepeatedSequenceLocs, [&](outliner::Candidate &C) {
    return !C.isAvailableAcrossAndOutOfSeq(Alpha::R23, TRI);
  });
  if (RepeatedSequenceLocs.size() < MinRepeats)
    return std::nullopt;

  unsigned SequenceSize = 0;
  for (const MachineInstr &MI : RepeatedSequenceLocs[0])
    SequenceSize += getInstSizeInBytes(MI);

  // Each call is a single bsr; the outlined function adds one ret.
  for (outliner::Candidate &C : RepeatedSequenceLocs)
    C.setCallInfo(MachineOutlinerDefault, /*CallOverhead=*/4);

  return std::make_unique<outliner::OutlinedFunction>(
      RepeatedSequenceLocs, SequenceSize, /*FrameOverhead=*/4,
      MachineOutlinerDefault);
}

outliner::InstrType AlphaInstrInfo::getOutliningTypeImpl(
    function_ref<MachineFunction *(const Function &)> GetMF,
    MachineBasicBlock::iterator &MBBI, unsigned Flags) const {
  const MachineInstr &MI = *MBBI;
  const Module &M = *MI.getMF()->getFunction().getParent();
  if (getModuleTextSizeEstimate(M, GetMF) > OutlinerMaxTextSize)
    return outliner::InstrType::Illegal;

  const TargetRegisterInfo *TRI = MI.getMF()->getSubtarget().getRegisterInfo();

  // Positions and debug markers do not affect the outlined code.
  if (MI.isDebugInstr() || MI.isPosition())
    return outliner::InstrType::Invisible;

  // Outlining across CFI would split the unwind state; control-transfer and
  // frame instructions cannot be moved either.
  if (MI.isCFIInstruction() || MI.isCall() || MI.isReturn() || MI.isBranch() ||
      MI.isTerminator() || MI.isInlineAsm() ||
      MI.getFlag(MachineInstr::FrameSetup) ||
      MI.getFlag(MachineInstr::FrameDestroy))
    return outliner::InstrType::Illegal;

  // Anything that refers to a symbol, constant pool, jump table, block address,
  // frame slot, or carries a relocation specifier is position- or
  // gp-dependent, so it is unsafe to move into a separate function.
  for (const MachineOperand &MO : MI.operands()) {
    if (MO.isGlobal() || MO.isSymbol() || MO.isCPI() || MO.isJTI() ||
        MO.isBlockAddress() || MO.isMBB() || MO.isFI() ||
        MO.getTargetFlags() != 0)
      return outliner::InstrType::Illegal;
  }

  // The global pointer, stack pointer, frame pointer, procedure value, return
  // address, assembler scratch and the $23 bsr link either differ in the
  // outlined function or are clobbered by the call sequence.
  for (MCPhysReg Reg : {Alpha::R29, Alpha::R30, Alpha::R15, Alpha::R27,
                        Alpha::R28, Alpha::R26, Alpha::R23}) {
    if (MI.readsRegister(Reg, TRI) || MI.modifiesRegister(Reg, TRI))
      return outliner::InstrType::Illegal;
  }

  return outliner::InstrType::Legal;
}

void AlphaInstrInfo::buildOutlinedFrame(
    MachineBasicBlock &MBB, MachineFunction &MF,
    const outliner::OutlinedFunction &OF) const {
  // The bsr left the return address in $23; jump back through it.
  MBB.addLiveIn(Alpha::R23);
  MBB.insert(MBB.end(),
             BuildMI(MF, DebugLoc(), get(Alpha::JMP)).addReg(Alpha::R23));
}

MachineBasicBlock::iterator AlphaInstrInfo::insertOutlinedCall(
    Module &M, MachineBasicBlock &MBB, MachineBasicBlock::iterator &It,
    MachineFunction &MF, outliner::Candidate &C) const {
  It = MBB.insert(It, BuildMI(MF, DebugLoc(), get(Alpha::BSR))
                          .addGlobalAddress(M.getNamedValue(MF.getName())));
  return It;
}

bool llvm::hasSoftwareCompletion(const MachineInstr &MI,
                                 const AlphaSubtarget &STI) {
  switch (MI.getOpcode()) {
  case Alpha::CVTST_S:
  case Alpha::CVTTQ_SVID:
    return true;
  default:
    break;
  }
  unsigned TrapClass = MI.getDesc().TSFlags & Alpha::TrapClassMask;
  if (!TrapClass)
    return false;
  // An instruction that came from inline assembly's parser never reaches here
  // as a MachineInstr, so the qualifier is always the subtarget's.
  return Alpha::getFPTrapSuffix(TrapClass, STI.hasIEEE(),
                                STI.hasFeature(Alpha::FeatureIEEEInexact),
                                STI.hasFeature(Alpha::FeatureFPTrapU))
      .starts_with("s");
}
