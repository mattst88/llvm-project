//===-- AlphaTargetMachine.cpp - Define TargetMachine for Alpha -----------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "AlphaTargetMachine.h"
#include "Alpha.h"
#include "AlphaMachineFunctionInfo.h"
#include "AlphaTargetObjectFile.h"
#include "AlphaTargetTransformInfo.h"
#include "TargetInfo/AlphaTargetInfo.h"
#include "llvm/CodeGen/GlobalISel/IRTranslator.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelect.h"
#include "llvm/CodeGen/GlobalISel/Legalizer.h"
#include "llvm/CodeGen/GlobalISel/Localizer.h"
#include "llvm/CodeGen/GlobalISel/RegBankSelect.h"
#include "llvm/CodeGen/MIRParser/MIParser.h"
#include "llvm/CodeGen/MachineScheduler.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Transforms/IPO/PartialInlining.h"
#include "llvm/Transforms/Scalar.h"
#include "llvm/Transforms/Scalar/LICM.h"
#include "llvm/Transforms/Scalar/LoopPassManager.h"
#include "llvm/Transforms/Scalar/LoopVersioningLICM.h"

using namespace llvm;

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeAlphaTarget() {
  RegisterTargetMachine<AlphaTargetMachine> X(getTheAlphaTarget());
  // The GlobalISel passes this target's pass config adds have to be registered
  // before anything can require them.
  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeGlobalISel(PR);
  initializeAlphaAsmPrinterPass(PR);
  initializeAlphaDAGToDAGISelLegacyPass(PR);
  initializeAlphaOptSExtPass(PR);
  initializeAlphaHoistPHIUsesPass(PR);
  initializeAlphaLowerSWARPass(PR);
  initializeAlphaSplitEarlyReturnPass(PR);
  initializeAlphaReplicateDispatchPass(PR);
  initializeAlphaMergeJumpTablesPass(PR);
  initializeAlphaSplitBranchPairsPass(PR);
  initializeAlphaRedundantSpillStorePass(PR);
  initializeAlphaSoftwareCompletionPass(PR);
  initializeAlphaZeroUndefFPPass(PR);
  initializeAlphaGuardFPTrapsPass(PR);
  initializeAlphaTrapBarriersPass(PR);
  initializeAlphaExpandAtomicPseudoPass(PR);
  initializeAlphaVerifyInvariantsPass(PR);
  initializeAlphaPreLegalizerCombinerPass(PR);
  initializeAlphaPostLegalizerCombinerPass(PR);
}

static Reloc::Model getEffectiveRelocModel(bool JIT,
                                           std::optional<Reloc::Model> RM) {
  if (!RM || JIT)
    return Reloc::Static;
  return *RM;
}

AlphaTargetMachine::AlphaTargetMachine(const Target &T, const Triple &TT,
                                       StringRef CPU, StringRef FS,
                                       const TargetOptions &Options,
                                       std::optional<Reloc::Model> RM,
                                       std::optional<CodeModel::Model> CM,
                                       CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, TT, CPU, FS, Options,
                               getEffectiveRelocModel(JIT, RM),
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      TLOF(std::make_unique<AlphaTargetObjectFile>()) {
  // Reconcile call-frame information across blocks so unwinding is correct at
  // any point, including within epilogues (see resetCFIToInitialState).
  setCFIFixup(true);
  // Outline repeated instruction sequences from minsize functions.
  // TargetPassConfig adds the pass only when Options.EnableMachineOutliner is
  // set, and nothing sets it for Alpha: clang's -moutline is wired up per
  // target and llc has no flag for it at all, so without this the pass can
  // never run.  setSupportsDefaultOutlining then confines it to the functions
  // shouldOutlineFromFunctionByDefault permits, which is the minsize ones.
  setMachineOutliner(true);
  setSupportsDefaultOutlining(true);
  // GlobalISel does not cover everything the SelectionDAG path does.  The
  // legalizer marks what is missing unsupported, to hand such a function to
  // that path.  That is a fallback rather than an error only if abort is
  // disabled.
  setGlobalISelAbort(GlobalISelAbortMode::DisableWithDiag);
  initAsmInfo();
}

MachineFunctionInfo *AlphaTargetMachine::createMachineFunctionInfo(
    BumpPtrAllocator &Allocator, const Function &F,
    const TargetSubtargetInfo *STI) const {
  return AlphaMachineFunctionInfo::create<AlphaMachineFunctionInfo>(Allocator,
                                                                    F, STI);
}

yaml::AlphaMachineFunctionInfo::AlphaMachineFunctionInfo(
    const llvm::AlphaMachineFunctionInfo &FuncInfo,
    const llvm::MachineFunction &MF)
    : UsesGP(FuncInfo.usesGP()), VarArgsOffset(FuncInfo.getVarArgsOffset()) {
  if (MF.getFunction().isVarArg())
    VarArgsFrameIndex =
        FrameIndex(FuncInfo.getVarArgsFrameIndex(), MF.getFrameInfo());
}

void yaml::AlphaMachineFunctionInfo::mappingImpl(yaml::IO &YamlIO) {
  MappingTraits<AlphaMachineFunctionInfo>::mapping(YamlIO, *this);
}

yaml::MachineFunctionInfo *
AlphaTargetMachine::createDefaultFuncInfoYAML() const {
  return new yaml::AlphaMachineFunctionInfo();
}

yaml::MachineFunctionInfo *
AlphaTargetMachine::convertFuncInfoToYAML(const MachineFunction &MF) const {
  return new yaml::AlphaMachineFunctionInfo(
      *MF.getInfo<AlphaMachineFunctionInfo>(), MF);
}

bool AlphaTargetMachine::parseMachineFunctionInfo(
    const yaml::MachineFunctionInfo &MFI, PerFunctionMIParsingState &PFS,
    SMDiagnostic &Error, SMRange &SourceRange) const {
  const auto &YamlMFI =
      static_cast<const yaml::AlphaMachineFunctionInfo &>(MFI);
  auto *FuncInfo = PFS.MF.getInfo<AlphaMachineFunctionInfo>();
  FuncInfo->setUsesGP(YamlMFI.UsesGP);
  FuncInfo->setVarArgsOffset(YamlMFI.VarArgsOffset);
  if (const std::optional<yaml::FrameIndex> &Ref = YamlMFI.VarArgsFrameIndex) {
    // Reading a function back can renumber its fixed objects, so look the
    // object up in the parser's table rather than computing its index.
    const DenseMap<unsigned, int> &Slots =
        Ref->IsFixed ? PFS.FixedStackObjectSlots : PFS.StackObjectSlots;
    auto It = Slots.find(Ref->FI);
    if (It == Slots.end()) {
      Error = SMDiagnostic(*PFS.SM, SMLoc(), "", 0, 0, SourceMgr::DK_Error,
                           "use of an undefined stack object", "", {}, {});
      SourceRange = Ref->SourceRange;
      return true;
    }
    FuncInfo->setVarArgsFrameIndex(It->second);
  }
  return false;
}

const AlphaSubtarget *
AlphaTargetMachine::getSubtargetImpl(const Function &F) const {
  Attribute CPUAttr = F.getFnAttribute("target-cpu");
  Attribute TuneAttr = F.getFnAttribute("tune-cpu");
  Attribute FSAttr = F.getFnAttribute("target-features");

  std::string CPU =
      CPUAttr.isValid() ? CPUAttr.getValueAsString().str() : TargetCPU;
  std::string TuneCPU =
      TuneAttr.isValid() ? TuneAttr.getValueAsString().str() : CPU;
  std::string FS =
      FSAttr.isValid() ? FSAttr.getValueAsString().str() : TargetFS;

  auto &I = SubtargetMap[CPU + TuneCPU + FS];
  if (!I)
    I = std::make_unique<AlphaSubtarget>(TargetTriple, CPU, TuneCPU, FS, *this);
  return I.get();
}

TargetTransformInfo
AlphaTargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<AlphaTTIImpl>(this, F));
}

static cl::opt<bool> EnableDeferMathErrno(
    "alpha-enable-defer-math-errno", cl::Hidden, cl::init(true),
    cl::desc("Set errno for the sqrt calls of a loop after the loop"));

static cl::opt<bool> EnableMergeSinCos(
    "alpha-enable-merge-sincos", cl::Hidden, cl::init(true),
    cl::desc("Make one sincos call of a sin and a cos that may set errno"));

static cl::opt<bool> AlphaAlwaysReduceLatency(
    "alpha-sched-always-reduce-latency", cl::Hidden, cl::init(true),
    cl::desc("Weigh latency in every pre-RA scheduling decision"));

static cl::opt<unsigned> AlphaReduceLatencyMinLatency(
    "alpha-sched-reduce-latency-min", cl::Hidden, cl::init(4),
    cl::desc("Weigh latency throughout only in a region with an instruction "
             "of at least this latency"));
static cl::opt<unsigned> AlphaReduceLatencyHeadroom(
    "alpha-sched-reduce-latency-headroom", cl::Hidden, cl::init(4),
    cl::desc("Weigh latency throughout only while every register pressure set "
             "has this many registers free"));

static cl::opt<bool> EnableLoadReuse(
    "alpha-enable-load-reuse", cl::Hidden, cl::init(true),
    cl::desc("Reuse a load from the previous iteration of a loop"));

static cl::opt<bool> EnablePartialInliner(
    "alpha-enable-partial-inliner", cl::Hidden, cl::init(true),
    cl::desc("Inline the early returns of a callee into its callers"));

static cl::opt<bool> EnableLVLICM(
    "alpha-enable-lvlicm", cl::Hidden, cl::init(true),
    cl::desc("Version loops on their pointers so LICM can promote them"));
static cl::opt<unsigned>
    LVLICMDepth("alpha-lvlicm-depth", cl::Hidden, cl::init(3),
                cl::desc("Deepest loop that LoopVersioningLICM may version"));
static cl::opt<unsigned>
    LVLICMChecks("alpha-lvlicm-checks", cl::Hidden, cl::init(2),
                 cl::desc("Most alias checks a version for LICM may make"));
static cl::opt<unsigned> LVLICMOuterChecks(
    "alpha-lvlicm-outer-checks", cl::Hidden, cl::init(8),
    cl::desc("Most alias checks a version for LICM of an outermost loop may "
             "make"));

static cl::opt<bool> EnableSelectOpt(
    "alpha-enable-select-opt", cl::Hidden, cl::init(true),
    cl::desc("Turn selects on a loop's critical path into branches"));

namespace llvm {
cl::opt<unsigned> AlphaLinkOnceInlineBonus(
    "alpha-linkonce-inline-bonus", cl::Hidden, cl::init(113),
    cl::desc("Inlining threshold bonus for a linkonce_odr callee"));
} // namespace llvm

namespace {
// An inner loop's checks run each time its parent goes round, in front of
// what may be a short trip; an outermost loop's run once per call.  bigfib's
// add-with-carry loop needs five, for a carry kept in memory.
struct AlphaLoopVersioningLICMPass
    : OptionalPassInfoMixin<AlphaLoopVersioningLICMPass> {
  PreservedAnalyses run(Loop &L, LoopAnalysisManager &AM,
                        LoopStandardAnalysisResults &AR, LPMUpdater &U) {
    unsigned Checks = L.isOutermost() ? LVLICMOuterChecks : LVLICMChecks;
    return LoopVersioningLICMPass(LVLICMDepth, Checks).run(L, AM, AR, U);
  }
};
} // namespace

// Version loops for LICM, then run LICM again only where that versioned a
// loop: elsewhere the extra run, and the analyses the versioning left behind,
// changed what the pipeline did to loops it did not touch, and cost coremark's
// matrix kernels 2% on an ES47.
PreservedAnalyses
AlphaVersionLoopsForLICMPass::run(Function &F, FunctionAnalysisManager &AM) {
  PreservedAnalyses PA =
      createFunctionToLoopPassAdaptor(AlphaLoopVersioningLICMPass()).run(F, AM);
  // The adaptor puts every loop in simplified form, so PA says little; a
  // versioned loop is one the pass marked as done.
  AM.invalidate(F, PA);
  auto &LI = AM.getResult<LoopAnalysis>(F);
  if (none_of(LI.getLoopsInPreorder(), [](Loop *L) {
        return findStringMetadataForLoop(L,
                                         "llvm.loop.licm_versioning.disable");
      })) {
    // What the pass asked of SCEV would otherwise outlive it.
    PA.abandon<ScalarEvolutionAnalysis>();
    AM.invalidate(F, PA);
    return PA;
  }
  PA.intersect(createFunctionToLoopPassAdaptor(LICMPass(LICMOptions()),
                                               /*UseMemorySSA=*/true)
                   .run(F, AM));
  return PA;
}

void AlphaTargetMachine::registerPassBuilderCallbacks(PassBuilder &PB) {
#define GET_PASS_REGISTRY "AlphaPassRegistry.def"
#include "llvm/Passes/TargetPassRegistry.inc"

  // Align local arrays before the vectorizer weighs their loads and stores,
  // and widen the indices of the loops it will not version itself.
  PB.registerVectorizerStartEPCallback([](FunctionPassManager &FPM,
                                          OptimizationLevel Level) {
    FPM.addPass(AlphaAlignLocalArraysPass());
    FPM.addPass(AlphaWidenIndicesPass());
    if (EnableMergeSinCos &&
        (Level == OptimizationLevel::O2 || Level == OptimizationLevel::O3))
      FPM.addPass(AlphaMergeSinCosPass());
    if (EnableDeferMathErrno &&
        (Level == OptimizationLevel::O2 || Level == OptimizationLevel::O3)) {
      // LICM takes the loads that the calls kept in the loop.
      FPM.addPass(AlphaDeferMathErrnoPass());
      FPM.addPass(createFunctionToLoopPassAdaptor(LICMPass(LICMOptions()),
                                                  /*UseMemorySSA=*/true));
    }
  });

  PB.registerOptimizerEarlyEPCallback(
      [](ModulePassManager &MPM, OptimizationLevel Level, ThinOrFullLTOPhase) {
        if (Level != OptimizationLevel::O2 && Level != OptimizationLevel::O3)
          return;
        // A call saves registers and reloads the gp, so a callee that usually
        // returns at once should test that in its caller: health's recursive
        // sim.
        if (EnablePartialInliner)
          MPM.addPass(PartialInlinerPass());
        // A hash's state lives in a struct behind a pointer, so its loop loads
        // and stores every field each pass, and the loads wait on the stores.
        // Versioning the loop on those pointers lets LICM keep the state in
        // registers: zstd's XXH64, and gemm's accumulator three loops deep.
        if (EnableLVLICM)
          MPM.addPass(createModuleToFunctionPassAdaptor(
              AlphaVersionLoopsForLICMPass()));
      });

  // After unrolling, which would copy the recurrences, and whose copies of a
  // load would each reuse the last copy's.
  PB.registerOptimizerLastEPCallback(
      [](ModulePassManager &MPM, OptimizationLevel Level, ThinOrFullLTOPhase) {
        if (Level != OptimizationLevel::O2 && Level != OptimizationLevel::O3)
          return;
        if (EnableLoadReuse)
          MPM.addPass(createModuleToFunctionPassAdaptor(AlphaLoadReusePass()));
      });
}

namespace {
class AlphaPassConfig : public TargetPassConfig {
public:
  AlphaPassConfig(AlphaTargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {
    if (TM.getOptLevel() != CodeGenOptLevel::None)
      substitutePass(&PostRASchedulerID, &PostMachineSchedulerID);
  }

  AlphaTargetMachine &getAlphaTargetMachine() const {
    return getTM<AlphaTargetMachine>();
  }

  void addIRPasses() override;
  bool addInstSelector() override;
  bool addIRTranslator() override;
  void addPreLegalizeMachineIR() override;
  bool addLegalizeMachineIR() override;
  void addPreRegBankSelect() override;
  bool addRegBankSelect() override;
  bool addGlobalInstructionSelect() override;
  bool addILPOpts() override;
  void addMachineSSAOptimization() override;
  void addPreRegAlloc() override;
  void addPreEmitPass() override;
  void addPreEmitPass2() override;
};
} // end anonymous namespace

void AlphaPassConfig::addIRPasses() {
  // Expand atomic operations (inserting the memory barriers this target uses).
  addPass(createAtomicExpandLegacyPass());
  // Prefetch the lines a loop streams through ahead of its loads.  This runs
  // before loop strength reduction so that the addresses N iterations ahead
  // come off the same induction variables.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createLoopDataPrefetchPass());
  TargetPassConfig::addIRPasses();
  // A select whose condition is a floating-point compare reaches the integer
  // side through ftoit, and one that picks the next address of a loop puts
  // the compare's whole latency on the loop-carried path.  A predicted branch
  // takes it off.
  if (getOptLevel() != CodeGenOptLevel::None && EnableSelectOpt)
    addPass(createSelectOptimizePass());
  // Put a divide that SimplifyCFG speculated into a select back behind its
  // guard, where a zero divisor cannot trap.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaGuardFPTraps());
  // Turn the vectors the SLP vectorizer was offered back into longwords.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaLowerSWAR());
  // Let shrink-wrapping keep an early return out of the frame.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaSplitEarlyReturn());
  // Give each handler of a switch-dispatched interpreter its own jmp.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaReplicateDispatch());
}

bool AlphaPassConfig::addILPOpts() {
  // Reassociate operation chains to shorten the critical path.
  addPass(&MachineCombinerID);
  return true;
}

void AlphaPassConfig::addMachineSSAOptimization() {
  TargetPassConfig::addMachineSSAOptimization();
  // Remove the sign extensions of 32-bit values that the DAG, built a block at
  // a time, could not see were already sign-extended.
  addPass(createAlphaOptSExt());
  // Let a loop counter and its next value share a register; this has to see
  // the extensions the pass above removed.
  addPass(createAlphaHoistPHIUses());
}

void AlphaPassConfig::addPreRegAlloc() {
  // Keep the destination of each instruction the OS may complete in software
  // off its inputs.  This is a correctness constraint, so it runs at -O0 too.
  addPass(createAlphaSoftwareCompletion());
  // Keep an arithmetic instruction speculated onto an undefined register
  // from trapping on the denormal it may hold.  Also correctness.
  addPass(createAlphaZeroUndefFP());
}

void AlphaPassConfig::addPreEmitPass() {
  // Under -mtrap-precision=i, follow each trapping FP instruction with a trapb.
  addPass(createAlphaTrapBarriers());
  // Drop the spills of a slot's own value that tail duplication leaves, and
  // turn a reload of a value still in a register into a copy.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaRedundantSpillStore());
  // Rewrite branches whose target is beyond the 21-bit displacement.
  addPass(&BranchRelaxationPassID);
}

void AlphaPassConfig::addPreEmitPass2() {
  // Build the ldq_l/stq_c loops, as late as the pipeline allows.  The
  // architecture requires that no memory access appear between the load locked
  // and the store conditional, and a spill, a reload or a reordering placed
  // there makes the store conditional fail every time round the loop, so the
  // expansion has to come after register allocation and the post-RA scheduler
  // -- and after anything later that could reintroduce one.  The machine
  // outliner is such a pass: it runs between addPreEmitPass and
  // addPreEmitPass2, and expanding before it would let it treat the loop as
  // ordinary instructions and outline through it, putting a bsr and its return
  // jump inside the reservation window, which the architecture allows to clear
  // the lock flag.
  addPass(createAlphaExpandAtomicPseudo());

  // Share the identical jump tables that replicated dispatch leaves.  Nothing
  // after this point edits the CFG.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaMergeJumpTables());

  // Then pad the code after calls and indirect jumps so that no octaword in
  // it holds two conditional branches; this needs the final instructions.
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaSplitBranchPairs());

  // Last of all, in builds with assertions or on request: check the properties
  // no test can observe -- the reservation window this pass just built,
  // -mno-fp-regs, and the global pointer.  It has to follow the expansion,
  // because before it the window is a single pseudo and there is nothing to
  // look inside.
  addPass(createAlphaVerifyInvariants());
}

bool AlphaPassConfig::addInstSelector() {
  addPass(createAlphaISelDag(getAlphaTargetMachine(), getOptLevel()));
  return false;
}

bool AlphaPassConfig::addIRTranslator() {
  addPass(new IRTranslatorLegacy(getOptLevel()));
  return false;
}

void AlphaPassConfig::addPreLegalizeMachineIR() {
  // The memory intrinsics have to be caught before the legalizer turns them
  // into libcalls; the combiner runs at -O0 too, where it inlines a copy of up
  // to 32 bytes rather than consulting the target's store limits.
  addPass(createAlphaPreLegalizerCombiner());
}

bool AlphaPassConfig::addLegalizeMachineIR() {
  addPass(new LegalizerLegacy());
  return false;
}

void AlphaPassConfig::addPreRegBankSelect() {
  if (getOptLevel() != CodeGenOptLevel::None)
    addPass(createAlphaPostLegalizerCombiner());
  // The IR translator emits every constant and address in the entry block, so
  // one that is used far away is live across the calls in between and takes a
  // callee-saved register and a spill.  The localizer sinks each such value to
  // its uses, which is what the SelectionDAG path gets for free by building a
  // DAG per block.
  addPass(new LocalizerLegacy());
}

bool AlphaPassConfig::addRegBankSelect() {
  addPass(new RegBankSelectLegacy());
  return false;
}

bool AlphaPassConfig::addGlobalInstructionSelect() {
  addPass(new InstructionSelectLegacy(getOptLevel()));
  return false;
}

namespace {
/// The generic strategy, less its acyclic-latency-limited mode.
///
/// GenericScheduler marks a loop body whose acyclic critical path outruns the
/// reorder buffer, and then weighs latency only for the first instruction of
/// each cycle, filling the rest of the cycle in source order.  On a loop body
/// whose cyclic path is nearly as long as its acyclic one, such as a DES
/// round, that leaves the long load-and-xor chains wherever the source put
/// them, and the out-of-order core cannot reach far enough ahead to recover.
class AlphaPreRASchedStrategy : public GenericScheduler {
public:
  AlphaPreRASchedStrategy(const MachineSchedContext *C) : GenericScheduler(C) {}

  void registerRoots() override {
    GenericScheduler::registerRoots();
    Rem.IsAcyclicLatencyLimited = false;
    ForceLatency = AlphaAlwaysReduceLatency &&
                   !DAG->MF.getFunction().hasMinSize() && hasLongLatency();
  }

  /// The generic strategy weighs latency only once the zone's remaining
  /// latency outruns the region's critical path.  A loop body of independent
  /// chains that feed one reduction, such as flops' polynomials, never does,
  /// so it keeps each chain's long-latency head (itoft and cvtqt) beside the
  /// rest of the chain, in source order.  The out-of-order core cannot look far
  /// enough ahead to start the next chain early, so weigh latency throughout.
  bool tryCandidate(SchedCandidate &Cand, SchedCandidate &TryCand,
                    SchedBoundary *Zone) const override {
    if (ForceLatency && hasHeadroom(Zone))
      TryCand.Policy.ReduceLatency = true;
    return GenericScheduler::tryCandidate(Cand, TryCand, Zone);
  }

private:
  /// Hoisting for latency lengthens live ranges, and the pressure heuristics
  /// act only once a set is over its limit, which is too late: interleaved,
  /// cft1st's butterfly hoisted both iterations' loads and spilled 37 values.
  /// Weigh latency only while every pressure set at the zone's boundary has
  /// headroom below its limit.  Choosing between the zones' candidates (no
  /// Zone), require it at both boundaries.
  bool hasHeadroom(const SchedBoundary *Zone) const {
    if (!DAG->isTrackingPressure())
      return true;
    if (!Zone)
      return hasHeadroom(DAG->getTopRPTracker()) &&
             hasHeadroom(DAG->getBotRPTracker());
    return hasHeadroom(Zone->isTop() ? DAG->getTopRPTracker()
                                     : DAG->getBotRPTracker());
  }

  bool hasHeadroom(const RegPressureTracker &RPT) const {
    const std::vector<unsigned> &P = RPT.getRegSetPressureAtPos();
    for (unsigned I = 0, E = P.size(); I != E; ++I)
      if (P[I] + AlphaReduceLatencyHeadroom >
          Context->RegClassInfo->getRegPressureSetLimit(I))
        return false;
    return true;
  }

  /// Hoisting a def lengthens its live range, and a block of short-latency
  /// loads and ALU operations gains little from it: in BZ2_decompress's state
  /// machine it only added spills.  Force latency only where there is a long
  /// latency (floating point, a conversion or a multiply) to hide.
  bool hasLongLatency() const {
    return any_of(DAG->SUnits, [](const SUnit &SU) {
      return SU.Latency >= AlphaReduceLatencyMinLatency;
    });
  }

  bool ForceLatency = false;
};
} // end anonymous namespace

ScheduleDAGInstrs *
AlphaTargetMachine::createMachineScheduler(MachineSchedContext *C) const {
  return createSchedLive<AlphaPreRASchedStrategy>(C);
}

TargetPassConfig *AlphaTargetMachine::createPassConfig(PassManagerBase &PM) {
  return new AlphaPassConfig(*this, PM);
}
