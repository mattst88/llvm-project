//===--- PARISC.h - Declare PA-RISC target feature support ------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_BASIC_TARGETS_PARISC_H
#define LLVM_CLANG_LIB_BASIC_TARGETS_PARISC_H

#include "clang/Basic/TargetInfo.h"
#include "clang/Basic/TargetOptions.h"
#include "llvm/Support/Compiler.h"
#include "llvm/TargetParser/Triple.h"

namespace clang {
namespace targets {

class LLVM_LIBRARY_VISIBILITY PARISCTargetInfo : public TargetInfo {
  static const TargetInfo::GCCRegAlias GCCRegAliases[];
  static const char *const GCCRegNames[];

  std::string CPU;
  bool HasPA20 = false;
  bool SoftFloat = false;

public:
  PARISCTargetInfo(const llvm::Triple &Triple, const TargetOptions &)
      : TargetInfo(Triple) {
    const bool IsWide = Triple.getArch() == llvm::Triple::hppa64;
    BigEndian = true;
    TLSSupported = true;

    IntWidth = IntAlign = 32;
    LongLongWidth = LongLongAlign = 64;

    if (IsWide) {
      // PA-RISC 2.0 wide, big-endian LP64.  Matches the hppa64 datalayout in
      // llvm/lib/TargetParser/TargetDataLayout.cpp.
      resetDataLayout(
          "E-m:e-p:64:64-i64:64-i128:128-f64:64-f128:128-n32:64-S128");
      LongWidth = LongAlign = 64;
      PointerWidth = PointerAlign = 64;
      SizeType = UnsignedLong;
      PtrDiffType = SignedLong;
      IntPtrType = SignedLong;
    } else {
      // PA-RISC 32-bit big-endian ILP32.
      resetDataLayout("E-m:e-p:32:32-i64:64-f64:64-n32-S64");
      LongWidth = LongAlign = 32;
      PointerWidth = PointerAlign = 32;
      SizeType = UnsignedInt;
      PtrDiffType = SignedInt;
      IntPtrType = SignedInt;
    }

    // GCC's BIGGEST_ALIGNMENT for hppa is 64 bits narrow, which is also what
    // the stack provides, so `__attribute__((aligned))` with no argument must
    // not promise more than the 8 bytes an alloca actually comes back with.
    // Wide, it is 128 bits, as is the stack.
    DefaultAlignForAttributeAligned = SuitableAlign = IsWide ? 128 : 64;

    // long double is double narrow, as in gcc's hppa-linux; wide it is the
    // 128-bit IEEE quad, 16-aligned, computed by libgcc's soft-fp routines.
    DoubleWidth = DoubleAlign = 64;
    if (IsWide) {
      LongDoubleWidth = LongDoubleAlign = 128;
      LongDoubleFormat = &llvm::APFloat::IEEEquad();
    } else {
      LongDoubleWidth = LongDoubleAlign = 64;
      LongDoubleFormat = &llvm::APFloat::IEEEdouble();
    }

    // gcc does every atomic of up to a doubleword without libatomic: a load
    // inline, and anything that writes through libgcc's __sync routines.  It
    // aligns an _Atomic object of the size of an integer mode as that mode,
    // which is a doubleword at most narrow and a quadword wide.
    MaxAtomicInlineWidth = 64;
    MaxAtomicPromoteWidth = IsWide ? 128 : 64;

    // The wide ABI only exists on PA-RISC 2.0 hardware.
    CPU = IsWide ? "pa8000" : "generic";
    HasPA20 = IsWide;
  }

  void getTargetDefines(const LangOptions &Opts,
                        MacroBuilder &Builder) const override;

  bool isValidCPUName(StringRef Name) const override;
  void fillValidCPUList(SmallVectorImpl<StringRef> &Values) const override;
  bool setCPU(StringRef Name) override;

  bool
  initFeatureMap(llvm::StringMap<bool> &Features, DiagnosticsEngine &Diags,
                 StringRef CPU,
                 const std::vector<std::string> &FeaturesVec) const override;

  bool handleTargetFeatures(std::vector<std::string> &Features,
                            DiagnosticsEngine &Diags) override;

  bool hasFeature(StringRef Feature) const override;

  ArrayRef<const char *> getGCCRegNames() const override;

  ArrayRef<TargetInfo::GCCRegAlias> getGCCRegAliases() const override;

  BuiltinVaListKind getBuiltinVaListKind() const override {
    return TargetInfo::VoidPtrBuiltinVaList;
  }

  // preserve_none, for interpreters that tail-call between handlers: the
  // narrow backend passes its integer arguments in %r4-%r18 and saves nothing
  // but %rp.
  CallingConvCheckResult checkCallingConvention(CallingConv CC) const override {
    if (CC == CC_C ||
        (CC == CC_PreserveNone && getTriple().getArch() == llvm::Triple::hppa))
      return CCCR_OK;
    return CCCR_Warning;
  }

  llvm::SmallVector<Builtin::InfosShard> getTargetBuiltins() const override {
    return {};
  }

  bool validateAsmConstraint(const char *&Name,
                             TargetInfo::ConstraintInfo &Info) const override {
    // Basic inline-asm constraint support; expand later.
    switch (*Name) {
    case 'f': // an FP register
      if (SoftFloat)
        return false;
      [[fallthrough]];
    case 'r':
    // 'q' is GCC's shift-amount-register (%sar) constraint; it appears only in
    // scheduling-hint asms, so a general register is an acceptable stand-in.
    case 'q':
      Info.setAllowsRegister();
      return true;
    // GCC's PA-RISC constant constraints.
    case 'I': // an 11-bit signed constant
      Info.setRequiresImmediate(-1024, 1023);
      return true;
    case 'J': // a 14-bit signed constant
      Info.setRequiresImmediate(-8192, 8191);
      return true;
    case 'L': // a 5-bit signed constant
      Info.setRequiresImmediate(-16, 15);
      return true;
    case 'M': // the constant 0
      Info.setRequiresImmediate(0, 0);
      return true;
    case 'K': // a constant zdepi can build
    case 'N': // a constant ldil can build
    case 'O': // a constant of the form 2^n-1
    case 'P': // a mask an extract or deposit can apply
      Info.setRequiresImmediate();
      return true;
    default:
      return false;
    }
  }

  std::string_view getClobbers() const override { return ""; }

  bool hasBitIntType() const override { return true; }

  // The backend lowers llvm.eh.sjlj.setjmp/longjmp, so __builtin_setjmp and
  // __builtin_longjmp are supported.
  bool hasSjLjLowering() const override { return true; }

  // PA-RISC predates IEEE 754-2008: a NaN whose leading fraction bit is set
  // signals, and one whose leading bit is clear is quiet.
  bool isNan2008() const override { return false; }
};

} // namespace targets
} // namespace clang

#endif // LLVM_CLANG_LIB_BASIC_TARGETS_PARISC_H
