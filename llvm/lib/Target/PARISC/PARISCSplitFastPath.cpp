//===-- PARISCSplitFastPath.cpp - Frameless fast paths --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A function that calls, spills or needs a stack slot anywhere sets up a
// frame and saves %r2 in its prologue. Shrink wrapping moves the prologue to
// the nearest common dominator of the blocks that need it, which is often the
// entry when the paths that need a frame start right after a test in the
// entry: a comparison function such as luaV_lessthan,
//
//   if (both are integers) return a < b;   // a few instructions
//   ... conversions and calls ...
//
// pays for the stw of %r2, the stw,ma of the frame, the callee-saved
// registers and their restores on its fast path.
//
// Split such a function. A copy of the whole function, F.slow, becomes an
// internal function. F keeps only the blocks reachable from its entry that
// need no frame and have no side effects, and every edge out of them becomes
// a tail call of F.slow with F's arguments. The fast path then returns
// without a frame, and the slow path runs the region a second time, which
// is safe because the region only reads memory. F.slow goes in
// .text.unlikely, so that the copies do not move the hot code around.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "PARISCSubtarget.h"
#include "PARISCTargetMachine.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/BranchProbabilityInfo.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/CycleInfo.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Debug.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include "llvm/Transforms/Utils/Local.h"
#include "llvm/Transforms/Utils/ValueMapper.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-split-fast-path"

STATISTIC(NumSplit, "Number of functions split into a frameless fast path");

static cl::opt<bool>
    EnableSplitFastPath("parisc-enable-split-fast-path", cl::Hidden,
                        cl::init(true),
                        cl::desc("Split a frameless fast path out of "
                                 "functions that need a frame elsewhere"));

static cl::opt<unsigned> MaxRegionSize(
    "parisc-split-fast-path-max-size", cl::Hidden, cl::init(64),
    cl::desc("Most instructions in the fast path of a split function"));

static cl::opt<unsigned> MaxReexec(
    "parisc-split-fast-path-max-reexec", cl::Hidden, cl::init(8),
    cl::desc("Without a profile, most instructions a split adds on average "
             "to a path that leaves the fast path"));

static cl::opt<unsigned> FrameCost(
    "parisc-split-fast-path-frame-cost", cl::Hidden, cl::init(10),
    cl::desc("Instructions a frame costs a path that returns without one"));

static cl::opt<bool>
    ColdSlow("parisc-split-fast-path-cold", cl::Hidden, cl::init(true),
             cl::desc("Place the copies of split functions in .text.unlikely"));

namespace {
class PARISCSplitFastPath : public ModulePass {
public:
  static char ID;
  PARISCSplitFastPath(const PARISCTargetMachine *TM = nullptr)
      : ModulePass(ID), TM(TM) {}
  bool runOnModule(Module &M) override;
  StringRef getPassName() const override {
    return "PA-RISC split frameless fast path";
  }

private:
  bool trySplit(Function &F);
  bool isFrameless(const Instruction &I) const;
  bool needsFrame(const Instruction &I) const;

  const PARISCTargetMachine *TM;
};
} // end anonymous namespace

char PARISCSplitFastPath::ID = 0;
INITIALIZE_PASS(PARISCSplitFastPath, DEBUG_TYPE,
                "PA-RISC split frameless fast path", false, false)

ModulePass *llvm::createPARISCSplitFastPathPass(const PARISCTargetMachine *TM) {
  return new PARISCSplitFastPath(TM);
}

static bool isFramelessType(Type *Ty) {
  if (Ty->isVoidTy() || Ty->isPointerTy() || Ty->isFloatTy() ||
      Ty->isDoubleTy() || Ty->isLabelTy() || Ty->isMetadataTy())
    return true;
  if (auto *IT = dyn_cast<IntegerType>(Ty))
    return IT->getBitWidth() <= 64;
  return false;
}

// Whether I can run without a frame and run twice: it has no side effect,
// and it is selected without a call or a stack slot.
bool PARISCSplitFastPath::isFrameless(const Instruction &I) const {
  if (auto *II = dyn_cast<IntrinsicInst>(&I)) {
    switch (II->getIntrinsicID()) {
    case Intrinsic::assume:
    case Intrinsic::expect:
    case Intrinsic::abs:
    case Intrinsic::smin:
    case Intrinsic::smax:
    case Intrinsic::umin:
    case Intrinsic::umax:
    case Intrinsic::ctlz:
    case Intrinsic::bswap:
    case Intrinsic::fabs:
    case Intrinsic::copysign:
    case Intrinsic::fshl:
    case Intrinsic::fshr:
    case Intrinsic::sadd_with_overflow:
    case Intrinsic::uadd_with_overflow:
    case Intrinsic::ssub_with_overflow:
    case Intrinsic::usub_with_overflow:
      break;
    default:
      return false;
    }
  } else if (isa<CallBase>(I)) {
    return false;
  }
  if (isa<AllocaInst>(I) || isa<LandingPadInst>(I) || isa<IndirectBrInst>(I) ||
      I.isAtomic() || I.isVolatile() || I.mayWriteToMemory() ||
      (I.mayHaveSideEffects() && !isa<AssumeInst>(I)))
    return false;
  if (!isFramelessType(I.getType()))
    return false;
  for (const Value *Op : I.operands()) {
    if (!isFramelessType(Op->getType()))
      return false;
  }
  switch (I.getOpcode()) {
  // A value moves between the integer and FP registers through memory, and
  // an unsigned conversion takes a stack slot of its own.
  case Instruction::FPToSI:
  case Instruction::FPToUI:
  case Instruction::SIToFP:
  case Instruction::UIToFP:
  case Instruction::FRem:
    return false;
  case Instruction::BitCast:
    return I.getType()->isFloatingPointTy() ==
           I.getOperand(0)->getType()->isFloatingPointTy();
  // A word divide is millicode, which links through %r31 and needs no frame;
  // a doubleword one calls __divdi3.
  case Instruction::UDiv:
  case Instruction::SDiv:
  case Instruction::URem:
  case Instruction::SRem:
    return I.getType()->getScalarSizeInBits() <= 32;
  default:
    return true;
  }
}

// Whether I needs a frame wherever it runs: a call that saves %r2 or a stack
// slot. A call the backend can turn into a sibling call does not, and neither
// do stores. Spills are not visible here.
bool PARISCSplitFastPath::needsFrame(const Instruction &I) const {
  if (auto *CB = dyn_cast<CallBase>(&I)) {
    if (auto *II = dyn_cast<IntrinsicInst>(CB))
      if (!isa<AnyMemIntrinsic>(II) && !II->mayHaveSideEffects())
        return false;
    if (isa<DbgInfoIntrinsic>(CB) || isa<LifetimeIntrinsic>(CB) ||
        isa<AssumeInst>(CB))
      return false;
    if (auto *CI = dyn_cast<CallInst>(CB)) {
      const Instruction *Next = CI->getNextNode();
      if (CI->isTailCall() && Next && isa<ReturnInst>(Next) &&
          (Next->getNumOperands() == 0 || Next->getOperand(0) == CI))
        return false;
    }
    return true;
  }
  switch (I.getOpcode()) {
  case Instruction::FPToSI:
  case Instruction::FPToUI:
  case Instruction::SIToFP:
  case Instruction::UIToFP:
  case Instruction::FRem:
    return true;
  case Instruction::BitCast:
    return I.getType()->isFloatingPointTy() !=
           I.getOperand(0)->getType()->isFloatingPointTy();
  default:
    return false;
  }
}

// The successors of BB, each once: an edge probability covers every edge
// between two blocks.
static SmallSetVector<BasicBlock *, 4> uniqueSuccessors(BasicBlock *BB) {
  return SmallSetVector<BasicBlock *, 4>(succ_begin(BB), succ_end(BB));
}

static bool canSplit(const Function &F) {
  if (F.isDeclaration() || F.isVarArg() || F.hasOptSize() ||
      F.hasFnAttribute(Attribute::Naked) ||
      F.hasFnAttribute(Attribute::AlwaysInline) ||
      F.hasFnAttribute(Attribute::ReturnsTwice) || F.hasPrefixData() ||
      F.hasPrologueData() || F.hasFnAttribute("patchable-function-entry") ||
      F.hasFnAttribute("function-instrument") ||
      F.hasFnAttribute("instrument-function-entry") ||
      F.hasFnAttribute("instrument-function-entry-inlined") ||
      F.getName().ends_with(".slow"))
    return false;
  for (const Argument &A : F.args())
    if (A.hasByValAttr() || A.hasStructRetAttr() || A.hasInAllocaAttr() ||
        A.hasPreallocatedAttr() || A.hasSwiftErrorAttr() ||
        !isFramelessType(A.getType()))
      return false;
  if (!isFramelessType(F.getReturnType()))
    return false;
  for (const BasicBlock &BB : F) {
    if (BB.hasAddressTaken())
      return false;
    for (const Instruction &I : BB)
      if (auto *CI = dyn_cast<CallInst>(&I))
        if (CI->isMustTailCall() || CI->canReturnTwice())
          return false;
  }
  return true;
}

bool PARISCSplitFastPath::trySplit(Function &F) {
  if (!canSplit(F))
    return false;

  DominatorTree DT(F);
  CycleInfo CI;
  CI.compute(F);
  BranchProbabilityInfo BPI(F, CI);
  auto IsCycleEntry = [&](BasicBlock *BB) {
    for (CycleRef C = CI.getCycle(BB); C; C = CI.getParentCycle(C))
      if (CI.isEntry(C, BB))
        return true;
    return false;
  };

  auto BlockIsFrameless = [&](const BasicBlock &BB) {
    if (BB.isEHPad())
      return false;
    for (const Instruction &I : BB)
      if (!isa<AllocaInst>(I) && !isFrameless(I)) {
        LLVM_DEBUG(dbgs() << "  needs a frame: " << I << "\n");
        return false;
      }
    return true;
  };

  auto Prob = [&](BasicBlock *From, BasicBlock *To) {
    BranchProbability P = BPI.getEdgeProbability(From, To);
    return double(P.getNumerator()) / BranchProbability::getDenominator();
  };

  // The region: frameless blocks reached from the entry without entering a
  // cycle, grown along the likeliest paths first while it is small enough.
  BasicBlock &Entry = F.getEntryBlock();
  if (!BlockIsFrameless(Entry))
    return false;
  SetVector<BasicBlock *> Region;
  SmallPtrSet<BasicBlock *, 8> Exits;
  bool HasRet = false;
  // Grow a region of up to Budget instructions, then drop the blocks that
  // only lead out of it: they cost the slow path and gain nothing. Return
  // the size of what is left.
  auto Grow = [&](unsigned Budget) {
    Region.clear();
    Exits.clear();
    HasRet = false;
    // The blocks next to the region, and how likely the region reaches them.
    SmallVector<std::pair<BasicBlock *, double>, 8> Frontier;
    auto Add = [&](BasicBlock *BB, double Freq) {
      Region.insert(BB);
      if (isa<ReturnInst>(BB->getTerminator()))
        HasRet = true;
      for (BasicBlock *Succ : uniqueSuccessors(BB)) {
        if (Region.contains(Succ) || Exits.contains(Succ))
          continue;
        double P = Freq * Prob(BB, Succ);
        auto It = find_if(Frontier, [&](auto &C) { return C.first == Succ; });
        if (It != Frontier.end())
          It->second += P;
        else if (IsCycleEntry(Succ) || !BlockIsFrameless(*Succ))
          Exits.insert(Succ);
        else
          Frontier.push_back({Succ, P});
      }
    };
    unsigned Size = Entry.size();
    Add(&Entry, 1.0);
    while (!Frontier.empty()) {
      auto *Best = max_element(
          Frontier, [](auto &A, auto &B) { return A.second < B.second; });
      auto [BB, Freq] = *Best;
      Frontier.erase(Best);
      if (Size + BB->size() > Budget) {
        Exits.insert(BB);
        continue;
      }
      Size += BB->size();
      Add(BB, Freq);
    }

    SmallPtrSet<BasicBlock *, 16> Useful;
    for (bool Changed = true; Changed;) {
      Changed = false;
      for (BasicBlock *BB : Region)
        if (!Useful.contains(BB) &&
            (isa<ReturnInst>(BB->getTerminator()) ||
             any_of(successors(BB),
                    [&](BasicBlock *Succ) { return Useful.contains(Succ); })))
          Changed |= Useful.insert(BB).second;
    }
    Region.remove_if([&](BasicBlock *BB) { return !Useful.contains(BB); });
    Exits.clear();
    Size = 0;
    for (BasicBlock *BB : Region) {
      Size += BB->size();
      for (BasicBlock *Succ : successors(BB))
        if (!Region.contains(Succ))
          Exits.insert(Succ);
    }
    return Size;
  };
  unsigned Size = 0;
  for (unsigned Budget : {2 * MaxRegionSize, 3 * MaxRegionSize / 2,
                          unsigned(MaxRegionSize), MaxRegionSize / 2})
    if ((Size = Grow(Budget)) <= MaxRegionSize)
      break;
  if (Size > MaxRegionSize) {
    LLVM_DEBUG(dbgs() << "SplitFastPath: " << F.getName() << ": " << Size
                      << " instructions\n");
    return false;
  }
  if (!HasRet || Exits.empty()) {
    LLVM_DEBUG(dbgs() << "SplitFastPath: " << F.getName()
                      << (HasRet ? ": no exit\n" : ": no fast return\n"));
    return false;
  }
  // A cycle in the region, which can only be irreducible, ends the split:
  // in RPO, an edge back to an earlier block of the region closes it.
  ReversePostOrderTraversal<Function *> RPOT(&F);
  SmallVector<BasicBlock *, 16> Topo;
  for (BasicBlock *BB : RPOT)
    if (Region.contains(BB))
      Topo.push_back(BB);
  DenseMap<BasicBlock *, unsigned> Order;
  for (BasicBlock *BB : Topo)
    Order[BB] = Order.size();
  for (BasicBlock *BB : Topo)
    for (BasicBlock *Succ : successors(BB))
      if (Region.contains(Succ) && Order[Succ] <= Order[BB])
        return false;

  // An allocation the region uses must stay with it, and it needs a frame.
  for (Instruction &I : Entry)
    if (isa<AllocaInst>(I))
      for (User *U : I.users())
        if (Region.contains(cast<Instruction>(U)->getParent()))
          return false;

  // Shrink wrapping saves the frame in the nearest common dominator of the
  // blocks that need it. Only the returns it dominates gain, and a function
  // that never needs a frame gains nothing.
  BasicBlock *Save = nullptr;
  auto NeedsFrameIn = [&](BasicBlock *BB) {
    if (DT.isReachableFromEntry(BB))
      Save = Save ? DT.findNearestCommonDominator(Save, BB) : BB;
  };
  for (BasicBlock &BB : F)
    for (Instruction &I : BB) {
      // A stack slot is needed where it is used.
      if (isa<AllocaInst>(I)) {
        for (User *U : I.users())
          NeedsFrameIn(cast<Instruction>(U)->getParent());
      } else if (needsFrame(I)) {
        NeedsFrameIn(&BB);
        break;
      }
    }
  if (!Save) {
    LLVM_DEBUG(dbgs() << "SplitFastPath: " << F.getName()
                      << ": needs no frame\n");
    return false;
  }

  // The probability, from each region block, of leaving the region.
  DenseMap<BasicBlock *, double> ExitProb;
  for (BasicBlock *BB : reverse(Topo)) {
    double P = 0;
    for (BasicBlock *Succ : uniqueSuccessors(BB))
      P += Prob(BB, Succ) * (Region.contains(Succ) ? ExitProb[Succ] : 1.0);
    ExitProb[BB] = P;
  }

  // The fast returns gain a frame; the slow path runs the region again and
  // branches to F.slow. A block of the region counts only the paths to it
  // within the region.
  DenseMap<BasicBlock *, double> RegionFreq;
  RegionFreq[&Entry] = 1.0;
  double Gain = 0, Cost = 0, ExitFreq = 0;
  for (BasicBlock *BB : Topo) {
    double Freq = RegionFreq[BB];
    for (BasicBlock *Succ : uniqueSuccessors(BB))
      if (Region.contains(Succ))
        RegionFreq[Succ] += Freq * Prob(BB, Succ);
    if (isa<ReturnInst>(BB->getTerminator()) && DT.dominates(Save, BB))
      Gain += Freq * FrameCost;
    Cost += Freq * ExitProb[BB] * BB->size();
    for (BasicBlock *Succ : uniqueSuccessors(BB))
      if (!Region.contains(Succ))
        ExitFreq += Freq * Prob(BB, Succ);
  }
  // Without a profile, the likely path is a guess, so bound the loss
  // instead: a slow path already sets up a frame and calls, and a few more
  // instructions on it cost little.
  double Reexec = Cost / ExitFreq;
  Cost += ExitFreq;
  LLVM_DEBUG(dbgs() << "SplitFastPath: " << F.getName() << ": " << Topo.size()
                    << " blocks, " << Size << " instructions, " << Exits.size()
                    << " exits, save in " << Save->getName() << ", gain "
                    << Gain << ", cost " << Cost << ", reexec " << Reexec
                    << "\n");
  if (Gain <= 0 || (F.hasProfileData() ? Gain <= Cost : Reexec > MaxReexec))
    return false;

  // F.slow: the whole function.
  ValueToValueMapTy VMap;
  Function *Slow = CloneFunction(&F, VMap);
  Slow->setName(F.getName() + ".slow");
  Slow->setLinkage(GlobalValue::InternalLinkage);
  Slow->setVisibility(GlobalValue::DefaultVisibility);
  Slow->setDLLStorageClass(GlobalValue::DefaultStorageClass);
  Slow->setUnnamedAddr(GlobalValue::UnnamedAddr::Global);
  Slow->setComdat(F.getComdat());
  Slow->setSection(F.getSection());
  Slow->setAlignment(F.getAlign());
  Slow->addFnAttr(Attribute::NoInline);
  Slow->removeFnAttr(Attribute::InlineHint);
  if (ColdSlow && !Slow->hasSection())
    Slow->setSectionPrefix("unlikely");

  // F: the region, leaving it through a tail call of F.slow.
  LLVMContext &Ctx = F.getContext();
  BasicBlock *Tail = BasicBlock::Create(Ctx, "slow", &F);
  IRBuilder<> B(Tail);
  SmallVector<Value *, 8> Args;
  for (Argument &A : F.args())
    Args.push_back(&A);
  CallInst *Call = B.CreateCall(Slow, Args);
  Call->setTailCallKind(CallInst::TCK_Tail);
  Call->setCallingConv(F.getCallingConv());
  AttributeList Attrs = F.getAttributes();
  SmallVector<AttributeSet, 8> ParamAttrs;
  for (unsigned I = 0, E = F.arg_size(); I != E; ++I)
    ParamAttrs.push_back(Attrs.getParamAttrs(I));
  Call->setAttributes(
      AttributeList::get(Ctx, AttributeSet(), Attrs.getRetAttrs(), ParamAttrs));
  if (DISubprogram *SP = F.getSubprogram())
    Call->setDebugLoc(DILocation::get(Ctx, 0, 0, SP));
  if (F.getReturnType()->isVoidTy())
    B.CreateRetVoid();
  else
    B.CreateRet(Call);

  for (BasicBlock *BB : Topo) {
    Instruction *Term = BB->getTerminator();
    for (unsigned I = 0, E = Term->getNumSuccessors(); I != E; ++I) {
      BasicBlock *Succ = Term->getSuccessor(I);
      if (Region.contains(Succ))
        continue;
      Succ->removePredecessor(BB, /*KeepOneInputPHIs=*/true);
      Term->setSuccessor(I, Tail);
    }
  }
  removeUnreachableBlocks(F);
  // The slow paths took the users of the stack slots with them.
  for (Instruction &I : make_early_inc_range(F.getEntryBlock()))
    if (isa<AllocaInst>(I) && I.use_empty())
      I.eraseFromParent();
  ++NumSplit;
  return true;
}

bool PARISCSplitFastPath::runOnModule(Module &M) {
  if (!EnableSplitFastPath || skipModule(M) || !TM)
    return false;
  bool Changed = false;
  SmallVector<Function *, 32> Worklist;
  for (Function &F : M)
    if (!F.isDeclaration())
      Worklist.push_back(&F);
  for (Function *F : Worklist) {
    if (TM->getSubtargetImpl(*F)->isWide())
      continue;
    Changed |= trySplit(*F);
  }
  return Changed;
}
