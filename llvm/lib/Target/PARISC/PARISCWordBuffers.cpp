//===-- PARISCWordBuffers.cpp - Word-wise logic on byte buffers -----------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// With no vector unit, byte-wise logic on buffers such as
//
//   char in[16], out[16];
//   for (i = 0; i < 16; ++i) out[i] ^= in[i];
//
// runs one byte at a time: two loads, an operation and a store per byte.  The
// SLP vectorizer has no vectors to make of it, and the DAG's store merging
// gives up once the buffers' chains are long.  Here the operations of a word's
// worth of bytes become one word operation: a word load from each source, one
// operation, one word store.
//
// That needs word-aligned buffers, as PA-RISC has no unaligned word loads or
// stores.  A static alloca of at least a word with less than word alignment
// is aligned to a word, which costs at most three bytes of frame and never a
// stack realignment.  Code often walks such buffers through pointers that swap
// between them (double buffering), and computeKnownBits gives up on a phi of
// phis, so the accesses would still be assumed unaligned.  The alignment of a
// load or store whose address is a web of phis, selects and constant offsets
// is the least alignment of the web's other inputs and of its offsets, and is
// recorded on the access.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/Statistic.h"
#include "llvm/Analysis/AliasAnalysis.h"
#include "llvm/Analysis/MemoryLocation.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/DataLayout.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Operator.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/Utils/Local.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-word-buffers"

STATISTIC(NumAligned, "Number of local buffers aligned to a word");
STATISTIC(NumMerged, "Number of word operations made of byte operations");

namespace {
class PARISCWordBuffers : public FunctionPass {
public:
  static char ID;
  PARISCWordBuffers() : FunctionPass(ID) {}
  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override {
    return "PA-RISC word-wise logic on byte buffers";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<AAResultsWrapperPass>();
    AU.setPreservesCFG();
  }
};

// A store of a bitwise operation of two loads, each address split into a base
// and a constant offset.
struct Element {
  StoreInst *St;
  LoadInst *LdA, *LdB;
  int64_t Off;
};

// Elements that store to one base from the same two bases, each source at a
// fixed distance from the store.
struct Group {
  unsigned Opcode;
  Type *Ty;
  const Value *StBase, *BaseA, *BaseB;
  int64_t DeltaA, DeltaB;
  SmallVector<Element, 8> Elts;
};
} // end anonymous namespace

char PARISCWordBuffers::ID = 0;
INITIALIZE_PASS_BEGIN(PARISCWordBuffers, DEBUG_TYPE,
                      "PA-RISC word-wise logic on byte buffers", false, false)
INITIALIZE_PASS_DEPENDENCY(AAResultsWrapperPass)
INITIALIZE_PASS_END(PARISCWordBuffers, DEBUG_TYPE,
                    "PA-RISC word-wise logic on byte buffers", false, false)

FunctionPass *llvm::createPARISCWordBuffersPass() {
  return new PARISCWordBuffers();
}

// The alignment of a pointer that is a phi or a select: the least alignment
// of the web of phis, selects and constant-offset GEPs it reaches, of the
// web's inputs and of every offset in it.  Each value of the web is an input
// plus a sum of those offsets, so it is aligned at least that much.
static Align webAlign(const Value *Root, const DataLayout &DL) {
  Align Result(Value::MaximumAlignment);
  SmallVector<const Value *, 8> Work{Root};
  SmallPtrSet<const Value *, 16> Seen{Root};
  unsigned IdxWidth = DL.getIndexTypeSizeInBits(Root->getType());
  while (!Work.empty() && Result > Align(1)) {
    const Value *V = Work.pop_back_val();
    auto Visit = [&](const Value *Op) {
      if (Seen.insert(Op).second)
        Work.push_back(Op);
    };
    if (const auto *PN = dyn_cast<PHINode>(V)) {
      for (const Value *In : PN->incoming_values())
        Visit(In);
      continue;
    }
    if (const auto *SI = dyn_cast<SelectInst>(V)) {
      Visit(SI->getTrueValue());
      Visit(SI->getFalseValue());
      continue;
    }
    if (const auto *GEP = dyn_cast<GEPOperator>(V)) {
      APInt Off(IdxWidth, 0);
      if (GEP->accumulateConstantOffset(DL, Off)) {
        if (!Off.isZero())
          Result = std::min(Result, Align(1ULL << Off.countr_zero()));
        Visit(GEP->getPointerOperand());
        continue;
      }
    }
    Result = std::min(Result, V->getPointerAlignment(DL));
  }
  return Result;
}

static const Value *splitAddress(const Value *Ptr, const DataLayout &DL,
                                 int64_t &Off) {
  APInt AP(DL.getIndexTypeSizeInBits(Ptr->getType()), 0);
  const Value *Base =
      Ptr->stripAndAccumulateConstantOffsets(DL, AP, /*AllowNonInbounds=*/true);
  Off = AP.getSExtValue();
  return Base;
}

static bool alignAccesses(Function &F, const DataLayout &DL) {
  const Align Word(4);
  bool Changed = false;
  for (Instruction &I : F.getEntryBlock()) {
    auto *AI = dyn_cast<AllocaInst>(&I);
    if (!AI || !AI->isStaticAlloca() || AI->getAlign() >= Word)
      continue;
    std::optional<TypeSize> Size = AI->getAllocationSize(DL);
    if (!Size || Size->isScalable() || Size->getFixedValue() < Word.value())
      continue;
    AI->setAlignment(Word);
    ++NumAligned;
    Changed = true;
  }

  for (BasicBlock &BB : F) {
    for (Instruction &I : BB) {
      if (!isa<LoadInst, StoreInst>(&I))
        continue;
      int64_t Off;
      const Value *Base = splitAddress(getLoadStorePointerOperand(&I), DL, Off);
      Align A = isa<PHINode, SelectInst>(Base) ? webAlign(Base, DL)
                                               : Base->getPointerAlignment(DL);
      A = commonAlignment(A, Off);
      if (A <= getLoadStoreAlignment(&I))
        continue;
      if (auto *LI = dyn_cast<LoadInst>(&I))
        LI->setAlignment(A);
      else
        cast<StoreInst>(&I)->setAlignment(A);
      Changed = true;
    }
  }
  return Changed;
}

static LoadInst *mergeableLoad(Value *V, BasicBlock *BB) {
  auto *LI = dyn_cast<LoadInst>(V);
  if (!LI || !LI->isSimple() || !LI->hasOneUse() || LI->getParent() != BB)
    return nullptr;
  return LI;
}

// Merge the elements [Begin, Begin + N) of G, which are consecutive, into one
// word operation if the accesses are aligned and the reordering is safe.
static bool mergeRun(Group &G, unsigned Begin, unsigned N, Type *WideTy,
                     AAResults &AA, const DataLayout &DL) {
  ArrayRef<Element> Run = ArrayRef(G.Elts).slice(Begin, N);
  Align Need(DL.getTypeStoreSize(WideTy));
  const Element &E0 = Run.front();
  if (E0.St->getAlign() < Need || E0.LdA->getAlign() < Need ||
      E0.LdB->getAlign() < Need)
    return false;

  // The word operation goes at the last of the instructions, so every load
  // after one of the stores moves above it, and every instruction between
  // the first and the last must leave the moved accesses alone.
  SmallPtrSet<Instruction *, 16> Members;
  SmallVector<StoreInst *, 8> Stores;
  Instruction *First = E0.St, *Last = E0.St;
  for (const Element &E : Run) {
    for (Instruction *I : {cast<Instruction>(E.St), cast<Instruction>(E.LdA),
                           cast<Instruction>(E.LdB),
                           cast<Instruction>(E.St->getValueOperand())}) {
      Members.insert(I);
      if (I->comesBefore(First))
        First = I;
      if (Last->comesBefore(I))
        Last = I;
    }
    Stores.push_back(E.St);
  }
  for (Instruction *I = First; I != Last; I = I->getNextNode()) {
    if (!isGuaranteedToTransferExecutionToSuccessor(I))
      return false;
    if (Members.contains(I)) {
      auto *LI = dyn_cast<LoadInst>(I);
      if (!LI)
        continue;
      for (StoreInst *SI : Stores)
        if (SI->comesBefore(LI) &&
            !AA.isNoAlias(MemoryLocation::get(SI), MemoryLocation::get(LI)))
          return false;
      continue;
    }
    if (I->mayWriteToMemory())
      return false;
    if (I->mayReadFromMemory())
      for (StoreInst *SI : Stores)
        if (isModSet(AA.getModRefInfo(SI, MemoryLocation::getOrNone(I))))
          return false;
  }

  IRBuilder<> B(Last);
  auto WideLoad = [&](LoadInst *L0, auto Get) {
    AAMDNodes MD = L0->getAAMetadata();
    for (const Element &E : Run.drop_front())
      MD = MD.merge(Get(E)->getAAMetadata());
    LoadInst *L = B.CreateAlignedLoad(WideTy, L0->getPointerOperand(),
                                      L0->getAlign(), L0->getName() + ".w");
    L->setAAMetadata(MD);
    return L;
  };
  LoadInst *A = WideLoad(E0.LdA, [](const Element &E) { return E.LdA; });
  LoadInst *Bv = WideLoad(E0.LdB, [](const Element &E) { return E.LdB; });
  Value *Op = B.CreateBinOp(static_cast<Instruction::BinaryOps>(G.Opcode), A,
                            Bv, E0.St->getValueOperand()->getName() + ".w");
  StoreInst *S =
      B.CreateAlignedStore(Op, E0.St->getPointerOperand(), E0.St->getAlign());
  AAMDNodes MD = E0.St->getAAMetadata();
  for (const Element &E : Run.drop_front())
    MD = MD.merge(E.St->getAAMetadata());
  S->setAAMetadata(MD);

  SmallVector<WeakTrackingVH, 24> Addrs;
  for (const Element &E : Run) {
    auto *V = cast<Instruction>(E.St->getValueOperand());
    for (Instruction *I : {cast<Instruction>(E.St), V, cast<Instruction>(E.LdA),
                           cast<Instruction>(E.LdB)}) {
      if (I != V)
        Addrs.push_back(getLoadStorePointerOperand(I));
      I->eraseFromParent();
    }
  }
  RecursivelyDeleteTriviallyDeadInstructionsPermissive(Addrs);
  ++NumMerged;
  return true;
}

static bool mergeBlock(BasicBlock &BB, AAResults &AA, const DataLayout &DL,
                       unsigned WordBits) {
  SmallVector<Group, 4> Groups;
  for (Instruction &I : BB) {
    auto *SI = dyn_cast<StoreInst>(&I);
    if (!SI || !SI->isSimple())
      continue;
    auto *Op = dyn_cast<BinaryOperator>(SI->getValueOperand());
    if (!Op || !Op->hasOneUse() || Op->getParent() != &BB ||
        !Op->isBitwiseLogicOp())
      continue;
    auto *Ty = dyn_cast<IntegerType>(Op->getType());
    if (!Ty || (Ty->getBitWidth() != 8 && Ty->getBitWidth() != 16) ||
        WordBits % Ty->getBitWidth())
      continue;
    LoadInst *L0 = mergeableLoad(Op->getOperand(0), &BB);
    LoadInst *L1 = mergeableLoad(Op->getOperand(1), &BB);
    if (!L0 || !L1)
      continue;

    int64_t OffS, Off0, Off1;
    const Value *SB = splitAddress(SI->getPointerOperand(), DL, OffS);
    const Value *B0 = splitAddress(L0->getPointerOperand(), DL, Off0);
    const Value *B1 = splitAddress(L1->getPointerOperand(), DL, Off1);
    bool Placed = false;
    for (Group &G : Groups) {
      if (G.Opcode != Op->getOpcode() || G.Ty != Ty || G.StBase != SB)
        continue;
      if (G.BaseA == B0 && G.DeltaA == Off0 - OffS && G.BaseB == B1 &&
          G.DeltaB == Off1 - OffS) {
        G.Elts.push_back({SI, L0, L1, OffS});
        Placed = true;
        break;
      }
      if (G.BaseA == B1 && G.DeltaA == Off1 - OffS && G.BaseB == B0 &&
          G.DeltaB == Off0 - OffS) {
        G.Elts.push_back({SI, L1, L0, OffS});
        Placed = true;
        break;
      }
    }
    if (!Placed)
      Groups.push_back({Op->getOpcode(),
                        Ty,
                        SB,
                        B0,
                        B1,
                        Off0 - OffS,
                        Off1 - OffS,
                        {{SI, L0, L1, OffS}}});
  }

  bool Changed = false;
  for (Group &G : Groups) {
    unsigned EltBytes = G.Ty->getIntegerBitWidth() / 8;
    unsigned N = WordBits / G.Ty->getIntegerBitWidth();
    if (G.Elts.size() < N)
      continue;
    llvm::stable_sort(G.Elts, [](const Element &L, const Element &R) {
      return L.Off < R.Off;
    });
    Type *WideTy = Type::getIntNTy(BB.getContext(), WordBits);
    for (unsigned I = 0; I + N <= G.Elts.size();) {
      bool Consecutive = true;
      for (unsigned K = 1; K < N && Consecutive; ++K)
        Consecutive = G.Elts[I + K].Off == G.Elts[I].Off + K * EltBytes;
      if (Consecutive && mergeRun(G, I, N, WideTy, AA, DL)) {
        Changed = true;
        I += N;
      } else {
        ++I;
      }
    }
  }
  return Changed;
}

bool PARISCWordBuffers::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  const DataLayout &DL = F.getDataLayout();
  bool Changed = alignAccesses(F, DL);
  AAResults &AA = getAnalysis<AAResultsWrapperPass>().getAAResults();
  unsigned WordBits = DL.getLargestLegalIntTypeSizeInBits();
  for (BasicBlock &BB : F)
    Changed |= mergeBlock(BB, AA, DL, WordBits);
  return Changed;
}
