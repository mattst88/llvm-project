//===-- PARISCFarCalls.cpp - Long sequences for calls out of bl's reach ---===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A narrow call is a bl, which reaches +-256KB.  A callee further away, or in
// another module, is reached through a stub the linker places between input
// sections, so the call must be within reach of one end of its own section.
// One past that point can be reached by neither, and the link fails ("too
// large for range extension thunk").
//
// gcc keeps a count of the bytes the translation unit has put in each section
// and gives a call its long sequence once the call is more than 240000 bytes
// in, leaving the rest of the reach for the stubs.  This does the same: it
// counts each section's functions as they go by, and rewrites each call past
// that point, direct, indirect, millicode or tail, into a far-call pseudo the
// AsmPrinter expands.  A function in a section of its own starts at zero.
//
// It runs before branch relaxation, which must see the longer sequences; the
// branches relaxation lengthens are why the limit leaves room.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCInstrInfo.h"
#include "PARISCSubtarget.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/InitializePasses.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-far-calls"

STATISTIC(NumFar, "Number of calls given a far sequence");

// gcc's MAX_PCREL17F_OFFSET.
static cl::opt<unsigned> FarCallOffset(
    "parisc-far-call-offset", cl::Hidden, cl::init(240000),
    cl::desc("Offset into its section past which a narrow call is far"));

// gcc's MAX_PCREL22_OFFSET, for PA2.0's b,l.
static cl::opt<unsigned> FarCall22Offset(
    "parisc-far-call22-offset", cl::Hidden, cl::init(7340000),
    cl::desc("Offset into its section past which a narrow b,l is far"));

// On PA2.0, expand every $$dyncall inline, giving each indirect call a branch
// of its own for the PA-8900 to predict: it predicts the one bv in $$dyncall
// from that bv's last target, so a call through it was mispredicted whenever
// the indirect call before it went elsewhere.  CPython's interpreter, which
// calls through a type's slots, ran 1.8% faster.
static cl::opt<bool> InlineDyncall(
    "parisc-inline-dyncall", cl::Hidden, cl::init(true),
    cl::desc("Expand $$dyncall inline at each indirect call on PA2.0"));

namespace {
class PARISCFarCalls : public MachineFunctionPass {
  // The bytes counted so far in each section functions share.
  StringMap<uint64_t> SectionSize;

public:
  static char ID;
  PARISCFarCalls() : MachineFunctionPass(ID) {}
  bool doInitialization(Module &M) override {
    SectionSize.clear();
    return false;
  }
  bool runOnMachineFunction(MachineFunction &MF) override;
  StringRef getPassName() const override { return "PA-RISC far calls"; }
  MachineFunctionProperties getRequiredProperties() const override {
    return MachineFunctionProperties().setNoVRegs();
  }
};
} // end anonymous namespace

char PARISCFarCalls::ID = 0;
INITIALIZE_PASS(PARISCFarCalls, DEBUG_TYPE, "PA-RISC far calls", false, false)

FunctionPass *llvm::createPARISCFarCallsPass() { return new PARISCFarCalls(); }

// The section \p MF shares with other functions, or none if it has one of its
// own.
static std::optional<std::string> sharedSection(const MachineFunction &MF) {
  const Function &F = MF.getFunction();
  if (F.hasSection())
    return F.getSection().str();
  if (F.hasComdat() || MF.getTarget().getFunctionSections())
    return std::nullopt;
  std::string Name = ".text";
  if (std::optional<StringRef> Prefix = F.getSectionPrefix())
    Name += ("." + *Prefix).str();
  return Name;
}

static unsigned getFarOpcode(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case PARISC::BL:
    return MI.getOperand(0).isGlobal() || MI.getOperand(0).isSymbol()
               ? PARISC::FAR_CALL
               : 0;
  case PARISC::BL22_NARROW:
    if (MI.getOperand(0).isSymbol() &&
        StringRef(MI.getOperand(0).getSymbolName()) == "$$dyncall")
      return PARISC::FAR_DYNCALL;
    return MI.getOperand(0).isGlobal() || MI.getOperand(0).isSymbol()
               ? PARISC::FAR_CALL
               : 0;
  case PARISC::BL_MILLICODE:
    if (MI.getOperand(0).isSymbol() &&
        StringRef(MI.getOperand(0).getSymbolName()) == "$$dyncall")
      return PARISC::FAR_DYNCALL;
    return PARISC::FAR_MILLICALL;
  case PARISC::BL_MILLI_DIV:
    return PARISC::FAR_MILLI_DIV;
  case PARISC::TAIL_CALL_DIRECT:
    return MI.getOperand(0).isGlobal() || MI.getOperand(0).isSymbol()
               ? PARISC::FAR_TAIL_CALL
               : 0;
  default:
    return 0;
  }
}

bool PARISCFarCalls::runOnMachineFunction(MachineFunction &MF) {
  const auto &ST = MF.getSubtarget<PARISCSubtarget>();
  // A wide call is a b,l, which reaches +-8MB.
  if (ST.isWide())
    return false;
  const TargetInstrInfo *TII = ST.getInstrInfo();

  std::optional<std::string> Section = sharedSection(MF);
  uint64_t Offset = Section ? SectionSize.lookup(*Section) : 0;
  Offset = alignTo(Offset, MF.getAlignment());

  bool Changed = false;
  for (MachineBasicBlock &MBB : MF) {
    Offset = alignTo(Offset, MBB.getAlignment());
    for (MachineInstr &MI : MBB) {
      unsigned Limit = MI.getOpcode() == PARISC::BL22_NARROW ? FarCall22Offset
                                                             : FarCallOffset;
      bool Dyncall = InlineDyncall && ST.hasPA20() && MI.isCall() &&
                     MI.getOperand(0).isSymbol() &&
                     StringRef(MI.getOperand(0).getSymbolName()) == "$$dyncall";
      if (Offset > Limit || Dyncall) {
        if (unsigned Opc = getFarOpcode(MI)) {
          // The operands stay: the callee, the arguments and the clobbers
          // the call already has.  The new sequence's own scratch registers
          // are added as defs.
          MI.setDesc(TII->get(Opc));
          for (MCPhysReg Reg : TII->get(Opc).implicit_defs())
            if (!MI.definesRegister(Reg, /*TRI=*/nullptr))
              MI.addOperand(MF, MachineOperand::CreateReg(Reg, /*isDef=*/true,
                                                          /*isImp=*/true));
          ++NumFar;
          Changed = true;
        }
      }
      Offset += TII->getInstSizeInBytes(MI);
    }
  }

  if (Section)
    SectionSize[*Section] = Offset;
  return Changed;
}
