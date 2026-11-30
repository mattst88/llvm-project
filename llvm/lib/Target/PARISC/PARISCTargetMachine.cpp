//===-- PARISCTargetMachine.cpp - PARISC Target Machine Implementation ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCTargetMachine.h"
#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetTransformInfo.h"
#include "TargetInfo/PARISCTargetInfo.h"
#include "llvm/BinaryFormat/Dwarf.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/CodeGen/GlobalISel/IRTranslator.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelect.h"
#include "llvm/CodeGen/GlobalISel/Legalizer.h"
#include "llvm/CodeGen/GlobalISel/RegBankSelect.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineScheduler.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/InitializePasses.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Transforms/IPO/PartialInlining.h"
#include "llvm/Transforms/Scalar.h"
#include "llvm/Transforms/Scalar/LICM.h"
#include "llvm/Transforms/Scalar/LoopPassManager.h"
#include "llvm/Transforms/Scalar/LoopVersioningLICM.h"

using namespace llvm;

namespace {
// A function pointer embedded in read-only data needs a function descriptor
// relocation (R_PARISC_FPTR64 in wide mode, R_PARISC_PLABEL32 in narrow), which
// the PA-RISC linker cannot place in a pure read-only section.  In the static
// relocation model the generic classifier drops such data into .rodata; promote
// any relocation-bearing read-only object to .data.rel.ro (matching GCC).
class PARISCELFTargetObjectFile : public TargetLoweringObjectFileELF {
  // A read-only global whose initializer needs a relocation must not stay
  // read-only: its function-descriptor relocation cannot be applied in a pure
  // read-only section.  Promote it so the section gets SHF_WRITE (.data.rel.ro
  // flags), for both compiler-selected and explicitly-named sections.
  static SectionKind promote(const GlobalObject *GO, SectionKind Kind) {
    if (Kind.isReadOnly())
      if (const auto *GV = dyn_cast<GlobalVariable>(GO))
        if (GV->hasInitializer() && GV->getInitializer()->needsRelocation())
          return SectionKind::getReadOnlyWithRel();
    return Kind;
  }

public:
  // The unwinder calls the personality routine through a function pointer,
  // and on PA-RISC that is a plabel, not the routine's address: the pointer
  // stored in DW.ref.<personality> needs P% as any other stored function
  // pointer does, or the call from another module lands nowhere.  gcc also
  // reaches the personality, the LSDA and the type info pc-relatively in
  // every relocation model, so an executable's .eh_frame never holds an
  // absolute pointer to a function in a shared library.
  void Initialize(MCContext &Ctx, const TargetMachine &TM) override {
    TargetLoweringObjectFileELF::Initialize(Ctx, TM);
    if (TM.getTargetTriple().getArch() != Triple::hppa)
      return;
    PersonalityEncoding = dwarf::DW_EH_PE_indirect | dwarf::DW_EH_PE_pcrel |
                          dwarf::DW_EH_PE_sdata4;
    LSDAEncoding = dwarf::DW_EH_PE_pcrel | dwarf::DW_EH_PE_sdata4;
    TTypeEncoding = dwarf::DW_EH_PE_indirect | dwarf::DW_EH_PE_pcrel |
                    dwarf::DW_EH_PE_sdata4;
  }

  void emitPersonalityValueImpl(MCStreamer &Streamer, const DataLayout &DL,
                                const MCSymbol *Sym,
                                const MachineModuleInfo *MMI) const override {
    uint16_t Spec = DL.getPointerSize() == 8 ? ELF::R_PARISC_FPTR64
                                             : ELF::R_PARISC_PLABEL32;
    const MCExpr *E = MCSymbolRefExpr::create(Sym, getContext());
    Streamer.emitValue(MCSpecifierExpr::create(E, Spec, getContext()),
                       DL.getPointerSize());
  }

  MCSection *SelectSectionForGlobal(const GlobalObject *GO, SectionKind Kind,
                                    const TargetMachine &TM) const override {
    return TargetLoweringObjectFileELF::SelectSectionForGlobal(
        GO, promote(GO, Kind), TM);
  }

  MCSection *getExplicitSectionGlobal(const GlobalObject *GO, SectionKind Kind,
                                      const TargetMachine &TM) const override {
    return TargetLoweringObjectFileELF::getExplicitSectionGlobal(
        GO, promote(GO, Kind), TM);
  }
};
} // end anonymous namespace

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializePARISCTarget() {
  RegisterTargetMachine<PARISCTargetMachine> X(getThePARISCTarget());
  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeGlobalISel(PR);
  initializePARISCAddImmBranchPass(PR);
  initializePARISCSplitFastPathPass(PR);
  initializePARISCBaseModifyPass(PR);
  initializePARISCRedundantExtractPass(PR);
  initializePARISCRedundantReloadPass(PR);
  initializePARISCHoistJumpTableBasePass(PR);
  initializePARISCExpandWordToFPPass(PR);
  initializePARISCFarCallsPass(PR);
  initializePARISCReplicateDispatchPass(PR);
  initializePARISCHoistDispatchTablePass(PR);
  initializePARISCThreadDispatchTablePass(PR);
  initializePARISCMergeJumpTablesPass(PR);
  initializePARISCDupComputedGotoPass(PR);
  initializePARISCSpeculateArmPass(PR);
  initializePARISCEarlyReturnPass(PR);
  initializePARISCFoldAddressPhisPass(PR);
  initializePARISCSplitZeroMulPass(PR);
  initializePARISCHoistIntToFPPass(PR);
  initializePARISCFPWordDividePass(PR);
  initializePARISCIndexedRowsPass(PR);
  initializePARISCFDivByConstantPass(PR);
  initializePARISCSmallRangeMulPass(PR);
  initializePARISCNarrowRemainderPass(PR);
  initializePARISCFPSelectBranchPass(PR);
  initializePARISCWideShiftBranchPass(PR);
  initializePARISCWordBuffersPass(PR);
  initializePARISCPreLegalizerCombinerPass(PR);
  initializePARISCPostLegalizerCombinerPass(PR);
}

static Reloc::Model getEffectiveRelocModel(bool JIT,
                                           std::optional<Reloc::Model> RM) {
  if (!RM || JIT)
    return Reloc::Static;
  return *RM;
}

PARISCTargetMachine::PARISCTargetMachine(const Target &T, const Triple &TT,
                                         StringRef CPU, StringRef FS,
                                         const TargetOptions &Options,
                                         std::optional<Reloc::Model> RM,
                                         std::optional<CodeModel::Model> CM,
                                         CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, TT, CPU, FS, Options,
                               getEffectiveRelocModel(JIT, RM),
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      TLOF(std::make_unique<PARISCELFTargetObjectFile>()) {
  initAsmInfo();
  // A shrink-wrapped frame's CFI starts part way through the function, so the
  // blocks laid out ahead of it need theirs fixed up.
  setCFIFixup(true);
  // Describe a parameter by its value on entry (DW_OP_entry_value) once its
  // register is reused, and each call's register arguments, as gcc does.
  setSupportsDebugEntryValues(true);
}

const PARISCSubtarget *
PARISCTargetMachine::getSubtargetImpl(const Function &F) const {
  Attribute CPUAttr = F.getFnAttribute("target-cpu");
  Attribute FSAttr = F.getFnAttribute("target-features");

  std::string CPU =
      CPUAttr.isValid() ? CPUAttr.getValueAsString().str() : TargetCPU;
  std::string FS =
      FSAttr.isValid() ? FSAttr.getValueAsString().str() : TargetFS;

  auto &I = SubtargetMap[CPU + FS];
  if (!I)
    I = std::make_unique<PARISCSubtarget>(TargetTriple, CPU, FS, *this);
  return I.get();
}

namespace {
class PARISCPassConfig : public TargetPassConfig {
public:
  PARISCPassConfig(PARISCTargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {
    // An ldil and ldo cost two cycles where they are used.  Hoisted, the pair
    // runs on every path to a common dominator, cold ones included, and takes
    // a register across everything between: luaD_precall built a stack limit
    // on entry for an overflow check that never fires.
    EnableConstantHoisting = false;
  }

  PARISCTargetMachine &getPARISCTargetMachine() const {
    return getTM<PARISCTargetMachine>();
  }

  void addIRPasses() override;
  bool addPreISel() override;
  bool addInstSelector() override;
  bool addIRTranslator() override;
  void addPreLegalizeMachineIR() override;
  bool addLegalizeMachineIR() override;
  void addPreRegBankSelect() override;
  bool addRegBankSelect() override;
  bool addGlobalInstructionSelect() override;
  void addPreRegAlloc() override;
  void addPostRegAlloc() override;
  void addPreSched2() override;
  void addPreEmitPass() override;
};
} // end anonymous namespace

static cl::opt<bool> EnableEarlyReturn(
    "parisc-enable-early-return", cl::Hidden, cl::init(true),
    cl::desc("Give paths to a return that have made no call their own return"));

static cl::opt<bool>
    EnableFoldAddressPhis("parisc-enable-fold-address-phis", cl::Hidden,
                          cl::init(true),
                          cl::desc("Recompute pointer phis of one address"));

static cl::opt<bool> EnableHoistIntToFP(
    "parisc-int-to-fp-before-branch", cl::Hidden, cl::init(true),
    cl::desc("Convert an integer that every successor converts before the "
             "branch"));

static cl::opt<bool> EnableZeroMulEdge(
    "parisc-mul-nonzero-edge", cl::Hidden, cl::init(true),
    cl::desc("Multiply a phi with zero arms on its nonzero edge only"));

static cl::opt<bool> EnableFPWordDivide(
    "parisc-enable-fp-word-divide", cl::Hidden, cl::init(true),
    cl::desc("Divide words by a variable through the FP unit"));

static cl::opt<bool> EnableIndexedRows(
    "parisc-enable-indexed-rows", cl::Hidden, cl::init(true),
    cl::desc("Index a loop's FP rows at an invariant distance"));

static cl::opt<bool> EnableFDivByConstant(
    "parisc-expand-fdiv-by-constant", cl::Hidden, cl::init(true),
    cl::desc("Divide doubles by constants as a multiply and a correction"));

static cl::opt<bool> EnableSmallRangeMul(
    "parisc-expand-small-range-mul", cl::Hidden, cl::init(true),
    cl::desc("Expand a multiply by a factor of at most four values"));

static cl::opt<bool> EnableNarrowRemainder(
    "parisc-enable-narrow-remainder", cl::Hidden, cl::init(true),
    cl::desc("Compute a 64-bit remainder by a word-sized constant in a word"));

static cl::opt<bool> EnableStrengthReduceMul(
    "parisc-enable-strength-reduce-mul", cl::Hidden, cl::init(true),
    cl::desc("Derive multiplies from a nearby one by adding"));

static cl::opt<bool> EnableWordBuffers(
    "parisc-enable-word-buffers", cl::Hidden, cl::init(true),
    cl::desc("Word-align local byte buffers so that byte-wise work on them "
             "merges into words"));

static cl::opt<bool>
    EnableWideShiftBranch("parisc-enable-wide-shift-branch", cl::Hidden,
                          cl::init(true),
                          cl::desc("Branch once on a doubleword shift"));

static cl::opt<bool> EnableFPSelectBranch(
    "parisc-enable-fp-select-branch", cl::Hidden, cl::init(true),
    cl::desc("Give selects sharing an FP compare one branch"));

static cl::opt<bool> EnableDeferMathErrno(
    "parisc-defer-math-errno", cl::Hidden, cl::init(true),
    cl::desc("Set errno for the sqrt calls of a loop after the loop"));

static cl::opt<bool> EnableLoadReuse(
    "parisc-load-reuse", cl::Hidden, cl::init(true),
    cl::desc("Reuse a load from the previous iteration of a loop"));

static cl::opt<bool> EnableMulAliasVersion(
    "parisc-mul-alias-version", cl::Hidden, cl::init(true),
    cl::desc("Version loops of word multiplies on their pointers aliasing"));

static cl::opt<bool> EnableMulRecurrence(
    "parisc-mul-recurrence", cl::Hidden, cl::init(true),
    cl::desc("Replace a multiply of induction variables with additions"));

void PARISCPassConfig::addIRPasses() {
  addPass(createAtomicExpandLegacyPass());
  TargetPassConfig::addIRPasses();
  if (getOptLevel() != CodeGenOptLevel::None) {
    // Pass a tail-calling interpreter's handler table to its handlers.
    addPass(createPARISCThreadDispatchTablePass());
    // A variable multiply goes through the FP unit and back through the stack,
    // which costs tens of cycles: (i + 1) * s is much cheaper as i * s + s.
    if (EnableStrengthReduceMul) {
      addPass(createStraightLineStrengthReducePass());
      addPass(createEarlyCSEPass());
    }
    if (EnableEarlyReturn)
      addPass(createPARISCEarlyReturnPass());
    if (EnableFoldAddressPhis)
      addPass(createPARISCFoldAddressPhisPass());
    if (EnableZeroMulEdge)
      addPass(createPARISCSplitZeroMulPass());
    if (EnableSmallRangeMul)
      addPass(createPARISCSmallRangeMulPass());
    if (EnableNarrowRemainder)
      addPass(createPARISCNarrowRemainderPass());
    if (EnableFPWordDivide)
      addPass(createPARISCFPWordDividePass());
    if (EnableIndexedRows)
      addPass(createPARISCIndexedRowsPass());
    if (EnableFDivByConstant)
      addPass(createPARISCFDivByConstantPass());
    if (EnableFPSelectBranch)
      addPass(createPARISCFPSelectBranchPass());
    if (EnableWideShiftBranch)
      addPass(createPARISCWideShiftBranchPass());
    if (EnableWordBuffers)
      addPass(createPARISCWordBuffersPass());
    if (EnableHoistIntToFP)
      addPass(createPARISCHoistIntToFPPass());
    // Give each handler of a switch-dispatched interpreter its own bv.
    addPass(createPARISCReplicateDispatch());
    // Return from the entry's frameless paths without the frame the rest of
    // the function needs.
    if (getOptLevel() >= CodeGenOptLevel::Default)
      addPass(createPARISCSplitFastPathPass(&getPARISCTargetMachine()));
  }
}

// After CodeGenPrepare, which sinks no-op casts into their users' blocks.
bool PARISCPassConfig::addPreISel() {
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCHoistDispatchTablePass());
  return false;
}

bool PARISCPassConfig::addIRTranslator() {
  addPass(new IRTranslatorLegacy(getOptLevel()));
  return false;
}

void PARISCPassConfig::addPreLegalizeMachineIR() {
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCPreLegalizerCombiner());
}

bool PARISCPassConfig::addLegalizeMachineIR() {
  addPass(new LegalizerLegacy());
  return false;
}

void PARISCPassConfig::addPreRegBankSelect() {
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCPostLegalizerCombiner());
}

bool PARISCPassConfig::addRegBankSelect() {
  addPass(new RegBankSelectLegacy());
  return false;
}

bool PARISCPassConfig::addGlobalInstructionSelect() {
  addPass(new InstructionSelectLegacy(getOptLevel()));
  return false;
}

bool PARISCPassConfig::addInstSelector() {
  addPass(createPARISCISelDag(getPARISCTargetMachine(), getOptLevel()));
  return false;
}

void PARISCPassConfig::addPreRegAlloc() {
  if (getOptLevel() != CodeGenOptLevel::None) {
    addPass(createPARISCRedundantExtractPass());
    addPass(createPARISCHoistJumpTableBasePass());
  }
  addPass(createPARISCExpandWordToFPPass());
}

void PARISCPassConfig::addPostRegAlloc() {
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCRedundantReloadPass());
}

void PARISCPassConfig::addPreSched2() {
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCBaseModifyPass());
}

void PARISCPassConfig::addPreEmitPass() {
  // A dispatch per incoming branch in computed-goto functions; before
  // relaxation, which must see where the copies went.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCDupComputedGoto());
  // Turn a branch around a one-instruction arm into one branch; before
  // relaxation, which must see the new branch's distance.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCSpeculateArmPass());
  // Give calls too far into their section for a bl the long sequences; before
  // relaxation, which must see their length.
  addPass(createPARISCFarCallsPass());
  // Room for the nops divide polarity may want, which relaxation must count.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCDivPolarityPass(/*Reserve=*/true));
  // Relax conditional/unconditional branches whose displacement exceeds the
  // PA-RISC comb/b field range.
  addPass(&BranchRelaxationPassID);
  // Close counted loops with addib; relaxation has left every branch in
  // addib's reach, and dropping the ldo keeps it there.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCAddImmBranchPass());
  // Fill branch/call delay slots (after relaxation, so it does not perturb
  // branch-distance decisions).
  addPass(createPARISCDelaySlotFillerPass());
  // Last, when the ALU queue slots of a loop are known.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCDivPolarityPass(/*Reserve=*/false));
  // Nothing edits the CFG from here on.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createPARISCMergeJumpTables());
}

// A call saves registers and reloads the gp, so a callee that usually returns at
// once should test that in its caller: health's recursive sim, as gcc does at -O2.
//
// A hash's state lives in a struct behind a pointer, so its loop loads and
// stores every field each pass, and the loads wait on the stores.  Versioning
// the loop on those pointers lets LICM keep the state in registers: zstd's
// XXH64 runs 39% faster.
void PARISCTargetMachine::registerPassBuilderCallbacks(PassBuilder &PB) {
#define GET_PASS_REGISTRY "PARISCPassRegistry.def"
#include "llvm/Passes/TargetPassRegistry.inc"

  PB.registerVectorizerStartEPCallback(
      [](FunctionPassManager &FPM, OptimizationLevel Level) {
        if (Level != OptimizationLevel::O2 && Level != OptimizationLevel::O3)
          return;
        // Before unrolling, which then copies the checked loop.
        if (EnableMulAliasVersion)
          FPM.addPass(PARISCMulAliasVersionPass());
        if (!EnableDeferMathErrno)
          return;
        // LICM takes the loads that the calls kept in the loop.
        FPM.addPass(PARISCDeferMathErrnoPass());
        FPM.addPass(createFunctionToLoopPassAdaptor(LICMPass(LICMOptions()),
                                                    /*UseMemorySSA=*/true));
      });

  // After unrolling, which would copy the recurrences, and whose copies of a
  // load would each reuse the last copy's.
  PB.registerOptimizerLastEPCallback([](ModulePassManager &MPM,
                                        OptimizationLevel Level,
                                        ThinOrFullLTOPhase) {
    if (Level != OptimizationLevel::O2 && Level != OptimizationLevel::O3)
      return;
    if (EnableLoadReuse)
      MPM.addPass(createModuleToFunctionPassAdaptor(PARISCLoadReusePass()));
    if (EnableMulRecurrence)
      MPM.addPass(createModuleToFunctionPassAdaptor(PARISCMulRecurrencePass()));
  });

  PB.registerOptimizerEarlyEPCallback([](ModulePassManager &MPM,
                                         OptimizationLevel Level,
                                         ThinOrFullLTOPhase) {
    if (Level != OptimizationLevel::O2 && Level != OptimizationLevel::O3)
      return;
    MPM.addPass(PartialInlinerPass());
    FunctionPassManager FPM;
    // A matrix multiply's innermost loop is at depth 3. It takes few checks, and
    // a many-pointer stencil's short rows do not repay them.
    FPM.addPass(createFunctionToLoopPassAdaptor(LoopVersioningLICMPass(
        /*MaxLoopDepth=*/3, /*MaxRuntimeChecks=*/2)));
    FPM.addPass(createFunctionToLoopPassAdaptor(LICMPass(LICMOptions()),
                                                /*UseMemorySSA=*/true));
    MPM.addPass(createModuleToFunctionPassAdaptor(std::move(FPM)));
  });
}

TargetTransformInfo
PARISCTargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<PARISCTTIImpl>(this, F));
}

static cl::opt<bool> IndirectBranchLatency(
    "parisc-indirect-branch-latency", cl::Hidden, cl::init(true),
    cl::desc("Schedule regions that end in an indirect branch for latency"));

namespace {
// The out-of-order PA 8000 model leaves the generic scheduler picking mostly
// by source order, but nothing past an indirect branch issues until its target
// is known.  In an interpreter's dispatch the loads of the next opcode, the
// table and its entry are the region's critical path, so start them first.
class PARISCPreRASchedStrategy : public GenericScheduler {
  bool EndsInIndirectBranch = false;

public:
  PARISCPreRASchedStrategy(const MachineSchedContext *C)
      : GenericScheduler(C) {}

  void initPolicy(MachineBasicBlock::iterator Begin,
                  MachineBasicBlock::iterator End,
                  unsigned NumRegionInstrs) override {
    GenericScheduler::initPolicy(Begin, End, NumRegionInstrs);
    MachineBasicBlock *MBB = Begin->getParent();
    EndsInIndirectBranch =
        IndirectBranchLatency && End != MBB->end() && End->isIndirectBranch();
  }

protected:
  bool tryCandidate(SchedCandidate &Cand, SchedCandidate &TryCand,
                    SchedBoundary *Zone) const override {
    if (EndsInIndirectBranch && Cand.isValid() && Zone &&
        !Zone->getCurrMOps() && tryLatency(TryCand, Cand, *Zone))
      return TryCand.Reason != NoCand;
    return GenericScheduler::tryCandidate(Cand, TryCand, Zone);
  }
};
} // namespace

ScheduleDAGInstrs *
PARISCTargetMachine::createMachineScheduler(MachineSchedContext *C) const {
  ScheduleDAGMILive *DAG =
      new ScheduleDAGMILive(C, std::make_unique<PARISCPreRASchedStrategy>(C));
  DAG->addMutation(createCopyConstrainDAGMutation(DAG->TII, DAG->TRI));
  if (C->MF->getSubtarget<PARISCSubtarget>().hasPA20Insns()) {
    DAG->addMutation(createPARISCStoreOrderMutation());
    DAG->addMutation(createPARISCFPReloadMutation());
    DAG->addMutation(createPARISCDivideOrderMutation());
    DAG->addMutation(createPARISCMulBatchMutation());
  }
  return DAG;
}

TargetPassConfig *PARISCTargetMachine::createPassConfig(PassManagerBase &PM) {
  return new PARISCPassConfig(*this, PM);
}

MachineFunctionInfo *PARISCTargetMachine::createMachineFunctionInfo(
    BumpPtrAllocator &Allocator, const Function &F,
    const TargetSubtargetInfo *STI) const {
  return PARISCMachineFunctionInfo::create<PARISCMachineFunctionInfo>(Allocator,
                                                                      F, STI);
}
