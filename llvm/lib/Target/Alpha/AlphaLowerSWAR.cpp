//===-- AlphaLowerSWAR.cpp - Rewrite longword-sized vectors as longwords --===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Alpha has no vector registers, and selection scalarizes a vector into one
// value per lane.  The target transform info nevertheless offers the SLP
// vectorizer vectors of four bytes or two words, costing their loads, stores
// and bitwise operations as those of a longword, since that is what they are:
// the operations act on each bit alone, so which lane a bit belongs to makes
// no difference to them.  This pass makes that true before selection sees the
// vectors, rewriting each such operation as the longword one, with a
// constant-index extract or insert as a shift and mask.
//
// A quadword would hold twice as many lanes, but the data a block cipher XORs
// was mostly just written a longword at a time, and on the EV6 a quadword load
// of bytes that two longword stores still in the store queue wrote takes a
// wrong-size replay trap: AES's decryption ran twice as long with quadwords.
//
// The rest of the cost model prices a vector the target-independent way, as
// the scalars of its lanes, and that is what selection makes of it.  A
// vector's lanes would have to be taken apart again for that, so the vectors
// that reach one another through their operands are rewritten all together or
// not at all: an add among them leaves them all to selection.
//
//===----------------------------------------------------------------------===//

#include "Alpha.h"
#include "llvm/ADT/EquivalenceClasses.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/Analysis/ConstantFolding.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/Utils/Local.h"
#include "llvm/Transforms/Utils/MetadataUtils.h"

using namespace llvm;

#define DEBUG_TYPE "alpha-lower-swar"
#define ALPHA_LOWER_SWAR_NAME "Alpha lower longword vectors"

namespace {
class AlphaLowerSWAR : public FunctionPass {
public:
  static char ID;
  AlphaLowerSWAR() : FunctionPass(ID) {}

  bool runOnFunction(Function &F) override;
  StringRef getPassName() const override { return ALPHA_LOWER_SWAR_NAME; }
};
} // end anonymous namespace

char AlphaLowerSWAR::ID = 0;

INITIALIZE_PASS(AlphaLowerSWAR, DEBUG_TYPE, ALPHA_LOWER_SWAR_NAME, false, false)

FunctionPass *llvm::createAlphaLowerSWAR() { return new AlphaLowerSWAR(); }

static constexpr unsigned SWARBits = 32;

static bool isSWARType(Type *Ty) {
  auto *VTy = dyn_cast<FixedVectorType>(Ty);
  return VTy && VTy->getElementType()->isIntegerTy() &&
         VTy->getScalarSizeInBits() >= 8 &&
         VTy->getPrimitiveSizeInBits() == SWARBits;
}

static bool isWordOrSWAR(Type *Ty) {
  return Ty->isIntegerTy(SWARBits) || isSWARType(Ty);
}

// Whether I touches a vector of longword size at all.
static bool isSWARInst(const Instruction &I) {
  if (isSWARType(I.getType()))
    return true;
  return any_of(I.operands(),
                [](const Use &U) { return isSWARType(U->getType()); });
}

static bool isRewritable(const Instruction &I) {
  if (auto *LI = dyn_cast<LoadInst>(&I))
    return LI->isSimple();
  if (auto *SI = dyn_cast<StoreInst>(&I))
    return SI->isSimple() && isSWARType(SI->getValueOperand()->getType());
  if (auto *EE = dyn_cast<ExtractElementInst>(&I))
    return isa<ConstantInt>(EE->getIndexOperand());
  if (auto *IE = dyn_cast<InsertElementInst>(&I))
    return isa<ConstantInt>(IE->getOperand(2));
  if (isa<BitCastInst>(I))
    return isWordOrSWAR(I.getType()) &&
           isWordOrSWAR(I.getOperand(0)->getType());
  if (!isSWARType(I.getType()))
    return false;
  switch (I.getOpcode()) {
  case Instruction::And:
  case Instruction::Or:
  case Instruction::Xor:
  case Instruction::PHI:
    return true;
  case Instruction::Select:
    return !I.getOperand(0)->getType()->isVectorTy();
  default:
    return false;
  }
}

bool AlphaLowerSWAR::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;

  // Join each vector to the instructions that define and use it, and give up
  // on any web with a member there is no longword form of.
  EquivalenceClasses<Value *> Webs;
  SmallPtrSet<Value *, 8> Bad;
  ReversePostOrderTraversal<Function *> RPOT(&F);
  SmallPtrSet<BasicBlock *, 32> Reachable(llvm::from_range, RPOT);
  for (BasicBlock &BB : F)
    for (Instruction &I : BB) {
      if (!isSWARInst(I))
        continue;
      Webs.insert(&I);
      for (Value *Op : I.operands())
        if (isSWARType(Op->getType()) && !isa<Constant>(Op)) {
          Webs.unionSets(&I, Op);
          if (isa<Argument>(Op))
            Bad.insert(Op);
        }
      // The rewrite goes in dominance order, which an unreachable block is
      // outside of.
      if (!isRewritable(I) || !Reachable.contains(&BB))
        Bad.insert(&I);
    }
  SmallPtrSet<Value *, 8> BadWebs;
  for (Value *V : Bad)
    BadWebs.insert(Webs.getLeaderValue(V));

  SmallVector<Instruction *, 32> Work;
  for (BasicBlock *BB : RPOT)
    for (Instruction &I : *BB)
      if (isSWARInst(I) && !BadWebs.contains(Webs.getLeaderValue(&I)))
        Work.push_back(&I);
  if (Work.empty())
    return false;

  const DataLayout &DL = F.getDataLayout();
  Type *WordTy = Type::getIntNTy(F.getContext(), SWARBits);
  DenseMap<Value *, Value *> Word;
  SmallVector<std::pair<PHINode *, PHINode *>, 4> PHIs;

  // The longword an operand stands for.  Everything in a web is rewritten
  // before its uses but for PHIs, whose incoming values are filled in last.
  auto GetWord = [&](Value *V) -> Value * {
    if (V->getType() == WordTy)
      return V;
    if (Value *W = Word.lookup(V))
      return W;
    // A vector built lane by lane starts from poison, which as a longword
    // would poison the lanes put into it as well; an undefined lane can be
    // anything, so make it zero.
    auto *C = cast<Constant>(V);
    auto *VTy = cast<FixedVectorType>(C->getType());
    SmallVector<Constant *, 8> Lanes;
    for (unsigned Idx = 0, E = VTy->getNumElements(); Idx != E; ++Idx) {
      Constant *L = C->getAggregateElement(Idx);
      if (!L)
        return ConstantExpr::getBitCast(C, WordTy);
      Lanes.push_back(!L || isa<UndefValue>(L)
                          ? Constant::getNullValue(VTy->getElementType())
                          : L);
    }
    return ConstantFoldCastOperand(Instruction::BitCast,
                                   ConstantVector::get(Lanes), WordTy, DL);
  };

  for (Instruction *I : Work) {
    IRBuilder<> B(I);
    Value *New = nullptr;
    if (auto *LI = dyn_cast<LoadInst>(I)) {
      Align A = std::max(LI->getAlign(),
                         getOrEnforceKnownAlignment(LI->getPointerOperand(),
                                                    Align(SWARBits / 8), DL));
      auto *NL = B.CreateAlignedLoad(WordTy, LI->getPointerOperand(), A);
      copyMetadataForLoad(*NL, *LI);
      New = NL;
    } else if (auto *SI = dyn_cast<StoreInst>(I)) {
      Align A = std::max(SI->getAlign(),
                         getOrEnforceKnownAlignment(SI->getPointerOperand(),
                                                    Align(SWARBits / 8), DL));
      auto *NS = B.CreateAlignedStore(GetWord(SI->getValueOperand()),
                                      SI->getPointerOperand(), A);
      NS->copyMetadata(*SI);
      continue;
    } else if (auto *EE = dyn_cast<ExtractElementInst>(I)) {
      Type *EltTy = EE->getType();
      uint64_t Idx = cast<ConstantInt>(EE->getIndexOperand())->getZExtValue();
      unsigned Bits = EltTy->getIntegerBitWidth();
      if (Idx * Bits >= SWARBits) {
        EE->replaceAllUsesWith(PoisonValue::get(EltTy));
      } else {
        Value *W = GetWord(EE->getVectorOperand());
        Value *Sh = B.CreateLShr(W, Idx * Bits);
        EE->replaceAllUsesWith(B.CreateTrunc(Sh, EltTy, EE->getName()));
      }
      continue;
    } else if (isa<BitCastInst>(I)) {
      New = GetWord(I->getOperand(0));
      if (I->getType() == WordTy) {
        I->replaceAllUsesWith(New);
        continue;
      }
    } else if (auto *IE = dyn_cast<InsertElementInst>(I)) {
      uint64_t Idx = cast<ConstantInt>(IE->getOperand(2))->getZExtValue();
      unsigned Bits = IE->getType()->getScalarSizeInBits();
      Value *W = GetWord(IE->getOperand(0));
      if (Idx * Bits >= SWARBits) {
        New = PoisonValue::get(WordTy);
      } else {
        uint64_t Mask = ~(maskTrailingOnes<uint64_t>(Bits) << (Idx * Bits)) &
                        maskTrailingOnes<uint64_t>(SWARBits);
        // A poison element is one poison lane, but in the word it would make
        // every lane poison.
        Value *Elt = IE->getOperand(1);
        if (!isGuaranteedNotToBeUndefOrPoison(Elt))
          Elt = B.CreateFreeze(Elt);
        Elt = B.CreateShl(B.CreateZExt(Elt, WordTy), Idx * Bits);
        New = B.CreateOr(B.CreateAnd(W, Mask), Elt);
      }
    } else if (auto *PN = dyn_cast<PHINode>(I)) {
      auto *NP = B.CreatePHI(WordTy, PN->getNumIncomingValues());
      PHIs.push_back({PN, NP});
      New = NP;
    } else if (auto *Sel = dyn_cast<SelectInst>(I)) {
      New = B.CreateSelect(Sel->getCondition(), GetWord(Sel->getTrueValue()),
                           GetWord(Sel->getFalseValue()));
    } else {
      New = B.CreateBinOp(cast<BinaryOperator>(I)->getOpcode(),
                          GetWord(I->getOperand(0)), GetWord(I->getOperand(1)));
    }
    if (isa<Instruction>(New) && !New->hasName())
      New->takeName(I);
    Word[I] = New;
  }

  for (auto [PN, NP] : PHIs)
    for (unsigned Idx = 0, E = PN->getNumIncomingValues(); Idx != E; ++Idx)
      NP->addIncoming(GetWord(PN->getIncomingValue(Idx)),
                      PN->getIncomingBlock(Idx));

  // What remains of the web uses only itself, PHIs in a loop among it.
  for (Instruction *I : Work)
    I->dropAllReferences();
  for (Instruction *I : Work)
    I->eraseFromParent();
  return true;
}
