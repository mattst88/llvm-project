//===-- PARISCAsmPrinter.cpp - PARISC LLVM assembly printer ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/PARISCMCTargetDesc.h"
#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "TargetInfo/PARISCTargetInfo.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Target/TargetMachine.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

namespace {
class PARISCAsmPrinter : public AsmPrinter {
public:
  explicit PARISCAsmPrinter(TargetMachine &TM,
                            std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer)) {}

  StringRef getPassName() const override { return "PARISC Assembly Printer"; }

  void emitStartOfAsmFile(Module &M) override;
  void emitInstruction(const MachineInstr *MI) override;
};
} // end anonymous namespace

// Emit a .LEVEL directive so the external assembler selects the right PA-RISC
// architecture mode.  Without it the hppa64 (wide) assembler defaults to 2.0w
// and rejects narrow constructs such as 4-byte .cfi_offset save slots emitted
// for 32-bit code (e.g. the compat 32-bit vDSO built by the same clang).  A
// narrow file names the level of the processor it is compiled for, as gcc
// does: gas marks the object with it, and accepts no PA 2.0 instruction in a
// PA 1.1 file.
void PARISCAsmPrinter::emitStartOfAsmFile(Module &M) {
  if (!OutStreamer->hasRawTextSupport())
    return;
  if (TM.getTargetTriple().getArch() == Triple::hppa64)
    OutStreamer->emitRawText(StringRef("\t.LEVEL 2.0w"));
  else if (TM.getMCSubtargetInfo().hasFeature(PARISC::FeaturePA20))
    OutStreamer->emitRawText(StringRef("\t.LEVEL 2.0"));
  else
    OutStreamer->emitRawText(StringRef("\t.LEVEL 1.1"));
}

void PARISCAsmPrinter::emitInstruction(const MachineInstr *MI) {
  MCInst TmpInst;
  // For pseudo instructions that survived to emission, do nothing.
  if (MI->isPseudo())
    return;
  // TODO: lower MI to TmpInst
  OutStreamer->emitInstruction(TmpInst, getSubtargetInfo());
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializePARISCAsmPrinter() {
  RegisterAsmPrinter<PARISCAsmPrinter> X(getThePARISCTarget());
}
