//===-- PARISCThreadDispatchTable.cpp - Pass a handler table to handlers --===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A tail-calling interpreter (CPython's Py_TAIL_CALL_INTERP) ends each handler
// in a call through a table of handlers:
//
//   musttail call preserve_nonecc ptr %h(...), %h = load (gep @table, %op)
//
// Every handler takes the table's address again, a load from the linkage
// table (addil; ldw), before the indexed load and the bv.  The computed-goto
// interpreter takes it once per call of the interpreter.
//
// When the table and its handlers are a closed world, give every handler one
// more parameter, the table's address, and pass it on at every call to a
// handler.  A handler then indexes the table it was given.  The callers
// outside the handlers pass the table itself.
//
// The world is closed when the table is an internal constant of internal
// functions of one type, the table is only indexed and loaded, what is loaded
// from it is only called, and the handlers are only called and stored in the
// table.  A musttail call to a handler must come from a handler, whose type
// changes with it.
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/ReplaceConstant.h"
#include "llvm/InitializePasses.h"
#include "llvm/Pass.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

#define DEBUG_TYPE "parisc-thread-dispatch-table"

static cl::opt<bool> EnableThreadDispatchTable(
    "parisc-enable-thread-dispatch-table", cl::Hidden, cl::init(true),
    cl::desc("Pass a tail-calling interpreter's handler table to its "
             "handlers"));

namespace {
class PARISCThreadDispatchTable : public ModulePass {
public:
  static char ID;
  PARISCThreadDispatchTable() : ModulePass(ID) {}
  bool runOnModule(Module &M) override;
  StringRef getPassName() const override {
    return "PA-RISC thread dispatch table";
  }

private:
  bool threadTable(Module &M, GlobalVariable &GV);
};
} // end anonymous namespace

char PARISCThreadDispatchTable::ID = 0;
INITIALIZE_PASS(PARISCThreadDispatchTable, DEBUG_TYPE,
                "PA-RISC thread dispatch table", false, false)

ModulePass *llvm::createPARISCThreadDispatchTablePass() {
  return new PARISCThreadDispatchTable();
}

// The handlers in a table of internal functions of one type and convention.
static bool getHandlers(GlobalVariable &GV, SetVector<Function *> &Fns) {
  if (!GV.hasLocalLinkage() || !GV.isConstant() || !GV.hasInitializer())
    return false;
  auto *CA = dyn_cast<ConstantArray>(GV.getInitializer());
  if (!CA || CA->getNumOperands() < 2)
    return false;
  FunctionType *FT = nullptr;
  for (Value *Op : CA->operands()) {
    auto *F = dyn_cast<Function>(Op);
    if (!F || !F->hasLocalLinkage() || F->isDeclaration() || F->isVarArg())
      return false;
    if (!FT)
      FT = F->getFunctionType();
    if (F->getFunctionType() != FT ||
        F->getCallingConv() != cast<Function>(CA->getOperand(0))->getCallingConv())
      return false;
    Fns.insert(F);
  }
  return true;
}

bool PARISCThreadDispatchTable::threadTable(Module &M, GlobalVariable &GV) {
  SetVector<Function *> Fns;
  if (!getHandlers(GV, Fns))
    return false;
  Function *F0 = Fns[0];
  FunctionType *FT = F0->getFunctionType();
  CallingConv::ID CC = F0->getCallingConv();

  // A call is one to a handler.
  auto IsHandlerCall = [&](const CallBase *CB) {
    return isa<CallInst>(CB) && CB->getFunctionType() == FT &&
           CB->getCallingConv() == CC && !CB->hasOperandBundles();
  };

  // Every use of the table is an index or a load, and every loaded handler is
  // only called.
  SmallVector<CallInst *, 64> Calls;
  SmallVector<Instruction *, 64> TableUses;
  auto CheckLoad = [&](LoadInst *LI) {
    if (LI->isVolatile())
      return false;
    for (User *U : LI->users()) {
      auto *CB = dyn_cast<CallBase>(U);
      if (!CB || CB->getCalledOperand() != LI || !IsHandlerCall(CB) ||
          is_contained(CB->args(), LI))
        return false;
      Calls.push_back(cast<CallInst>(CB));
    }
    return true;
  };
  for (User *U : GV.users()) {
    auto *I = dyn_cast<Instruction>(U);
    if (!I)
      return false;
    if (auto *LI = dyn_cast<LoadInst>(I)) {
      if (!CheckLoad(LI))
        return false;
    } else if (auto *GEP = dyn_cast<GetElementPtrInst>(I)) {
      if (GEP->getPointerOperand() != &GV)
        return false;
      for (User *GU : GEP->users()) {
        auto *LI = dyn_cast<LoadInst>(GU);
        if (!LI || !CheckLoad(LI))
          return false;
      }
    } else {
      return false;
    }
    TableUses.push_back(I);
  }

  // The handlers outside the table: the functions of the same type that a
  // handler calls, or that make a musttail call to one (CPython's error,
  // start_frame and exception_unwind).
  auto IsCandidate = [&](const Function &F) {
    return F.getFunctionType() == FT && F.getCallingConv() == CC &&
           F.hasLocalLinkage() && !F.isDeclaration();
  };
  for (bool Grew = true; Grew;) {
    Grew = false;
    for (Function &F : M) {
      if (Fns.count(&F) || !IsCandidate(F))
        continue;
      bool Linked = any_of(F.users(), [&](User *U) {
        auto *CB = dyn_cast<CallBase>(U);
        return CB && CB->getCalledOperand() == &F &&
               Fns.count(CB->getFunction());
      });
      for (Instruction &I : instructions(F)) {
        auto *CI = dyn_cast<CallInst>(&I);
        if (Linked || !CI || !CI->isMustTailCall())
          continue;
        auto *Callee = dyn_cast<Function>(CI->getCalledOperand());
        Linked = (Callee && Fns.count(Callee)) || is_contained(Calls, CI);
      }
      if (Linked) {
        Fns.insert(&F);
        Grew = true;
      }
    }
  }

  // Every handler is only called directly or stored in the table.
  for (Function *F : Fns)
    for (User *U : F->users()) {
      if (U == GV.getInitializer())
        continue;
      auto *CB = dyn_cast<CallBase>(U);
      if (!CB || CB->getCalledOperand() != F || !IsHandlerCall(CB) ||
          is_contained(CB->args(), F))
        return false;
      Calls.push_back(cast<CallInst>(CB));
    }

  // A musttail call keeps its caller's type, so it must be in a handler.
  // A handler's own musttail calls must all be to handlers.
  for (CallInst *CI : Calls)
    if (CI->isMustTailCall() && !Fns.count(CI->getFunction()))
      return false;
  for (Function *F : Fns)
    for (Instruction &I : instructions(F))
      if (auto *CI = dyn_cast<CallInst>(&I))
        if (CI->isMustTailCall() && !is_contained(Calls, CI))
          return false;

  // Make the new handlers and move the bodies into them.
  SmallVector<Type *, 8> Params(FT->params());
  Params.push_back(GV.getType());
  auto *NewFT = FunctionType::get(FT->getReturnType(), Params, false);
  DenseMap<Function *, Function *> NewFns;
  for (Function *F : Fns) {
    Function *NF =
        Function::Create(NewFT, F->getLinkage(), F->getAddressSpace(), "");
    NF->copyAttributesFrom(F);
    NF->copyMetadata(F, 0);
    NF->takeName(F);
    M.getFunctionList().insert(F->getIterator(), NF);
    NF->splice(NF->begin(), F);
    for (auto [A, NA] : zip(F->args(), NF->args())) {
      A.replaceAllUsesWith(&NA);
      NA.takeName(&A);
    }
    NF->getArg(FT->getNumParams())->setName("table");
    NewFns[F] = NF;
  }

  // A handler indexes the table it is given.
  for (Instruction *I : TableUses)
    if (Function *NF = I->getFunction(); NF->getFunctionType() == NewFT)
      I->replaceUsesOfWith(&GV, NF->getArg(FT->getNumParams()));

  // Pass the table on at every call to a handler.
  for (CallInst *CI : Calls) {
    Function *Caller = CI->getFunction();
    Value *Table = Caller->getFunctionType() == NewFT
                       ? static_cast<Value *>(Caller->getArg(FT->getNumParams()))
                       : &GV;
    Value *Callee = CI->getCalledOperand();
    if (auto *F = dyn_cast<Function>(Callee))
      Callee = NewFns.lookup(F);
    SmallVector<Value *, 8> Args(CI->args());
    Args.push_back(Table);
    auto *NC = CallInst::Create(NewFT, Callee, Args, "", CI->getIterator());
    NC->setCallingConv(CI->getCallingConv());
    NC->setTailCallKind(CI->getTailCallKind());
    NC->setAttributes(CI->getAttributes());
    NC->setDebugLoc(CI->getDebugLoc());
    NC->copyMetadata(*CI);
    NC->takeName(CI);
    CI->replaceAllUsesWith(NC);
    CI->eraseFromParent();
  }

  for (Function *F : Fns) {
    F->replaceAllUsesWith(NewFns[F]);
    F->eraseFromParent();
  }

  // The table is no longer only loaded, but it still holds code addresses:
  // say so for the printer, and for the calls, which cannot see it any more.
  MDNode *MD = MDNode::get(M.getContext(), {});
  GV.setMetadata(PARISC::CodeAddressMD, MD);
  for (Instruction *I : TableUses) {
    if (isa<LoadInst>(I))
      I->setMetadata(PARISC::CodeAddressMD, MD);
    else
      for (User *U : I->users())
        cast<LoadInst>(U)->setMetadata(PARISC::CodeAddressMD, MD);
  }
  return true;
}

bool PARISCThreadDispatchTable::runOnModule(Module &M) {
  if (!EnableThreadDispatchTable || skipModule(M))
    return false;
  SmallVector<GlobalVariable *, 4> Tables;
  for (GlobalVariable &GV : M.globals()) {
    SetVector<Function *> Fns;
    // A table with a handler of preserve_none: other conventions keep their
    // arguments in the four argument registers, which a fifth would overflow.
    if (getHandlers(GV, Fns) &&
        Fns[0]->getCallingConv() == CallingConv::PreserveNone)
      Tables.push_back(&GV);
  }
  bool Changed = false;
  for (GlobalVariable *GV : Tables) {
    // Make the constant indexes into the table instructions.
    convertUsersOfConstantsToInstructions({GV});
    Changed |= threadTable(M, *GV);
  }
  return Changed;
}
