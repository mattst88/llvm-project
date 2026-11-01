//===- PARISC.cpp ---------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ABIInfoImpl.h"
#include "TargetInfo.h"

using namespace clang;
using namespace clang::CodeGen;

//===----------------------------------------------------------------------===//
// PA-RISC 32-bit ABI Implementation
//===----------------------------------------------------------------------===//

namespace {

// PA-RISC passes and returns an aggregate of at most two words in registers,
// and only goes through memory for anything larger.  The default ABI puts every
// aggregate in memory, which disagrees with GCC for every struct, _Complex or
// similar value of 8 bytes or less -- both as an argument and as a return
// value.  A larger argument is passed as a pointer to a copy the caller makes,
// and a larger return value goes through the caller's buffer.
class PARISCABIInfo : public DefaultABIInfo {
  // The wide (64-bit) ABI is the same idea with different numbers, and one
  // real difference: it never passes an aggregate by reference.  However big
  // it is, it travels by value in as many argument slots as it needs, running
  // from the argument registers into the stack arguments beyond the eighth.
  bool IsWide;

public:
  PARISCABIInfo(CodeGenTypes &CGT, bool IsWide)
      : DefaultABIInfo(CGT), IsWide(IsWide) {}

  // Both directions share the rule, so they share the classification: at most
  // two words travel in registers, right-justified as if the aggregate were a
  // big-endian integer of its own size.
  ABIArgInfo classifySmallAggregate(QualType Ty) const;
  // gcc passes and returns a vector exactly as an aggregate of its size, in
  // the general registers, whatever its elements.
  static bool isAggregate(QualType Ty) {
    return isAggregateTypeForABI(Ty) || Ty->isVectorType();
  }
  ABIArgInfo classifyReturnType(QualType RetTy) const;
  ABIArgInfo classifyArgumentType(QualType Ty) const;

  void computeInfo(CGFunctionInfo &FI) const override {
    if (!getCXXABI().classifyReturnType(FI))
      FI.getReturnInfo() = classifyReturnType(FI.getReturnType());
    for (auto &I : FI.arguments())
      I.info = classifyArgumentType(I.type);
  }

  // DefaultABIInfo::classifyArgumentType is not virtual, so the inherited
  // EmitVAArg would classify with the base version and read a small aggregate
  // as though it had been passed indirectly, while the caller passed it in
  // registers.  Re-implement it here so va_arg agrees with the call.
  RValue EmitVAArg(CodeGenFunction &CGF, Address VAListAddr, QualType Ty,
                   AggValueSlot Slot) const override {
    ABIArgInfo AI = classifyArgumentType(Ty);

    // An empty aggregate occupies nothing and was never passed, so there is
    // no argument to step over.
    if (AI.isIgnore())
      return Slot.asRValue();

    // Wide: the va_list walks upwards over doubleword slots.  A scalar
    // narrower than its slot is right-justified, an aggregate (an [N x i64]
    // of its own bytes) left-justified, and anything wider than a doubleword
    // starts on an even slot, as it does in the argument list.
    if (IsWide) {
      TypeInfoChars TI = getContext().getTypeInfoInChars(Ty);
      if (!AI.isIndirect() && TI.Width > CharUnits::fromQuantity(8))
        TI.Align = CharUnits::fromQuantity(16);
      return emitVoidPtrVAArg(CGF, VAListAddr, Ty, AI.isIndirect(), TI,
                              CharUnits::fromQuantity(8),
                              /*AllowHigherAlign=*/true, Slot);
    }

    // A small aggregate travels as an integer of its own width, right-justified
    // in one or two argument words.  Read whole words -- the backend's va_arg
    // only understands the plain scalar widths, not the i24/i40/i56 the
    // aggregate itself coerces to -- then narrow to the aggregate's width and
    // write it into aggregate-shaped storage.  Truncating keeps the low end,
    // which is where the bytes are, and this target is big-endian, so they land
    // in the order the aggregate expects.
    if (AI.isDirect() && isAggregate(Ty)) {
      uint64_t Size = getContext().getTypeSize(Ty);
      llvm::Type *SlotTy =
          llvm::IntegerType::get(getVMContext(), Size <= 32 ? 32 : 64);
      llvm::Value *Val =
          CGF.Builder.CreateVAArg(VAListAddr.emitRawPointer(CGF), SlotTy);
      llvm::Type *CoerceTy = AI.getCoerceToType();
      if (CoerceTy != SlotTy)
        Val = CGF.Builder.CreateTrunc(Val, CoerceTy);
      Address Tmp = CGF.CreateMemTemp(Ty, "va.arg");
      CGF.Builder.CreateStore(Val, Tmp.withElementType(CoerceTy));
      return CGF.EmitLoadOfAnyValue(CGF.MakeAddrLValue(Tmp, Ty), Slot);
    }

    return CGF.EmitLoadOfAnyValue(
        CGF.MakeAddrLValue(EmitVAArgInstr(CGF, VAListAddr, Ty, AI), Ty), Slot);
  }
};

// Returns an empty ABIArgInfo-carrying optional shape: coerce the aggregate to
// an integer of exactly its width when it fits in the two registers.  The
// coerced load is big-endian, so the bytes keep their memory order, and a
// narrow value is widened into the low end of the register -- which is where
// PA-RISC expects it.
ABIArgInfo PARISCABIInfo::classifySmallAggregate(QualType Ty) const {
  uint64_t Size = getContext().getTypeSize(Ty);
  return ABIArgInfo::getDirect(llvm::IntegerType::get(getVMContext(), Size));
}

ABIArgInfo PARISCABIInfo::classifyArgumentType(QualType Ty) const {
  if (isAggregate(Ty)) {
    uint64_t Size = getContext().getTypeSize(Ty);
    // A C++ record that is not trivial for the purpose of calls goes in
    // memory whatever its size, as the Itanium ABI requires: the caller
    // copy-constructs a temporary and passes its address.
    if (CGCXXABI::RecordArgABI RAA = getRecordArgABI(Ty, getCXXABI()))
      return getNaturalAlignIndirect(Ty, getDataLayout().getAllocaAddrSpace(),
                                     RAA == CGCXXABI::RAA_DirectInMemory);
    if (Size == 0)
      return ABIArgInfo::getIgnore();
    if (IsWide) {
      // Every aggregate travels by value, filling whole doublewords: it takes
      // as many argument slots as it has doublewords, and the ninth slot
      // onwards is memory, so a large one simply spans the boundary.  Coercing
      // to an array of doublewords hands the backend one value per slot, and a
      // value narrower than its slot is left-justified, which is what reading
      // the aggregate's own bytes big-endian-first already gives.
      uint64_t Slots = (Size + 63) / 64;
      llvm::Type *Word = llvm::Type::getInt64Ty(getVMContext());
      if (Slots == 1)
        return ABIArgInfo::getDirect(Word);
      return ABIArgInfo::getDirect(llvm::ArrayType::get(Word, Slots));
    }
    if (Size <= 64)
      return classifySmallAggregate(Ty);
    // Larger: GCC hands the callee a pointer to a copy the caller made, and
    // the callee owns that copy -- it writes to the parameter through the
    // pointer.  That is a plain indirect argument, not byval: a byval pointer
    // promises the caller's object comes back untouched, so a clang caller
    // passed its own object and a GCC callee scribbled on it.
    return getNaturalAlignIndirect(Ty, getDataLayout().getAllocaAddrSpace(),
                                   /*ByVal=*/false);
  }
  return DefaultABIInfo::classifyArgumentType(Ty);
}

ABIArgInfo PARISCABIInfo::classifyReturnType(QualType RetTy) const {
  if (RetTy->isVoidType())
    return ABIArgInfo::getIgnore();

  if (isAggregate(RetTy)) {
    uint64_t Size = getContext().getTypeSize(RetTy);
    if (Size == 0)
      return ABIArgInfo::getIgnore();

    // Up to two words come back in r28 and r29, right-justified, so a 3-byte
    // aggregate arrives in the low 3 bytes of r28 and a 5-byte one in the low
    // byte of r28 plus all of r29.  Anything wider goes through the buffer
    // whose address the caller passes in r28.  The words are twice as wide in
    // the wide ABI, so the boundary moves with them.
    if (IsWide) {
      if (Size <= 128) {
        llvm::Type *Word = llvm::Type::getInt64Ty(getVMContext());
        if (Size <= 64)
          return ABIArgInfo::getDirect(Word);
        return ABIArgInfo::getDirect(llvm::ArrayType::get(Word, 2));
      }
      return getNaturalAlignIndirect(RetTy,
                                     getDataLayout().getAllocaAddrSpace());
    }
    if (Size <= 64)
      return classifySmallAggregate(RetTy);

    return getNaturalAlignIndirect(RetTy, getDataLayout().getAllocaAddrSpace());
  }

  // The wide ABI returns every integer narrower than a doubleword extended to
  // the whole of r28 by its signedness -- int and unsigned included -- and gcc
  // callers use r28 as it stands.
  if (IsWide) {
    if (const auto *ED = RetTy->getAsEnumDecl())
      RetTy = ED->getIntegerType();
    if (RetTy->isIntegralOrEnumerationType() && !RetTy->isBitIntType() &&
        getContext().getTypeSize(RetTy) < 64)
      return ABIArgInfo::getExtend(RetTy);
  }

  return DefaultABIInfo::classifyReturnType(RetTy);
}

class PARISCTargetCodeGenInfo : public TargetCodeGenInfo {
  bool IsWide;

public:
  PARISCTargetCodeGenInfo(CodeGen::CodeGenTypes &CGT, bool IsWide)
      : TargetCodeGenInfo(std::make_unique<PARISCABIInfo>(CGT, IsWide)),
        IsWide(IsWide) {}

  // fmpynfadd computes -(a * b) + c and nothing computes a * b - c, so fusing
  // the left product of a * b - c * d leaves a separate fneg.
  bool preferFMulAddOfSubtrahend() const override { return true; }

  // The low two bits of a return pointer hold the privilege level the caller
  // runs at, 3 in user mode, and are not part of the address.  GCC's
  // __builtin_extract_return_addr clears them; its __builtin_frob_return_addr
  // changes nothing.
  llvm::Value *decodeReturnAddress(CodeGen::CodeGenFunction &CGF,
                                   llvm::Value *Address) const override {
    return CGF.Builder.CreateIntrinsic(
        llvm::Intrinsic::ptrmask, {Address->getType(), CGF.IntPtrTy},
        {Address, llvm::ConstantInt::getSigned(CGF.IntPtrTy, -4)});
  }

  // A narrow function pointer may be a plabel, and two plabels for one
  // function need not be the same word: a non-PIC executable's plabel for a
  // library function is its own, not the library's.  gcc compares what
  // libgcc's __canonicalize_funcptr_for_compare makes of each side, the
  // function's entry address.  A wide function pointer is the address of
  // the function's official descriptor, which is unique.
  llvm::Value *
  canonicalizeFunctionPointerForCompare(CodeGen::CodeGenFunction &CGF,
                                        llvm::Value *FnPtr) const override {
    if (IsWide)
      return FnPtr;
    // A member function pointer's function is an integer.
    llvm::Type *Ty = FnPtr->getType();
    llvm::Type *PtrTy = CGF.Builder.getPtrTy();
    if (Ty->isIntegerTy())
      FnPtr = CGF.Builder.CreateIntToPtr(FnPtr, PtrTy);
    llvm::FunctionType *FTy = llvm::FunctionType::get(PtrTy, PtrTy, false);
    llvm::AttrBuilder B(CGF.getLLVMContext());
    B.addAttribute(llvm::Attribute::NoUnwind);
    B.addAttribute(llvm::Attribute::WillReturn);
    B.addMemoryAttr(llvm::MemoryEffects::none());
    llvm::FunctionCallee F = CGF.CGM.CreateRuntimeFunction(
        FTy, "__canonicalize_funcptr_for_compare",
        llvm::AttributeList::get(CGF.getLLVMContext(),
                                 llvm::AttributeList::FunctionIndex, B));
    llvm::Value *Canon = CGF.EmitNounwindRuntimeCall(F, FnPtr);
    return Ty->isIntegerTy() ? CGF.Builder.CreatePtrToInt(Canon, Ty) : Canon;
  }
};

} // namespace

std::unique_ptr<TargetCodeGenInfo>
CodeGen::createPARISCTargetCodeGenInfo(CodeGenModule &CGM) {
  return std::make_unique<PARISCTargetCodeGenInfo>(
      CGM.getTypes(), CGM.getTarget().getTriple().isHPPA64());
}
