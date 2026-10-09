//===--- PARISC.cpp - Implement PA-RISC target feature support ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "clang/Basic/Diagnostic.h"
#include "clang/Basic/MacroBuilder.h"
#include "llvm/ADT/StringSwitch.h"

using namespace clang;
using namespace clang::targets;

namespace {
struct PARISCCPUInfo {
  llvm::StringLiteral Name;
  bool IsPA20;
};

// The processors GCC accepts for -mschedule=, spelled the way LLVM's
// ProcessorModel records in PARISC.td name them.
constexpr PARISCCPUInfo CPUInfo[] = {
    {{"generic"}, false},  {{"pa7000"}, false}, {{"pa7100"}, false},
    {{"pa7100lc"}, false}, {{"pa7200"}, false}, {{"pa7300lc"}, false},
    {{"pa8000"}, true},    {{"pa8200"}, true},  {{"pa8500"}, true},
    {{"pa8700"}, true},
};

const PARISCCPUInfo *findCPU(StringRef Name) {
  for (const PARISCCPUInfo &Info : CPUInfo)
    if (Info.Name == Name)
      return &Info;
  return nullptr;
}
} // namespace

// PA-RISC register names: r0-r31 and the FP data registers fr4-fr31 (GCC
// uses %r0 etc. in inline asm).  %fr0-%fr3 hold the FP status and exception
// registers, and GCC has no name for them either.
const char *const PARISCTargetInfo::GCCRegNames[] = {
    "r0",   "r1",   "r2",   "r3",   "r4",   "r5",   "r6",   "r7",   "r8",
    "r9",   "r10",  "r11",  "r12",  "r13",  "r14",  "r15",  "r16",  "r17",
    "r18",  "r19",  "r20",  "r21",  "r22",  "r23",  "r24",  "r25",  "r26",
    "r27",  "r28",  "r29",  "r30",  "r31",  "fr4",  "fr5",  "fr6",  "fr7",
    "fr8",  "fr9",  "fr10", "fr11", "fr12", "fr13", "fr14", "fr15", "fr16",
    "fr17", "fr18", "fr19", "fr20", "fr21", "fr22", "fr23", "fr24", "fr25",
    "fr26", "fr27", "fr28", "fr29", "fr30", "fr31",
};

ArrayRef<const char *> PARISCTargetInfo::getGCCRegNames() const {
  return llvm::ArrayRef(GCCRegNames);
}

// clang-format off
const TargetInfo::GCCRegAlias PARISCTargetInfo::GCCRegAliases[] = {
    {{"rp"}, "r2"},    {{"dp"}, "r27"},         {{"sp"}, "r30"},
    {{"mrp"}, "r31"},  {{"ret0", "rv"}, "r28"}, {{"ret1"}, "r29"},
    {{"arg0"}, "r26"}, {{"arg1"}, "r25"},       {{"arg2"}, "r24"},
    {{"arg3"}, "r23"},
    // The 32-bit GCC also names the right half of each FP register.  The
    // backend never allocates a right half, so naming one names the whole
    // register, which is conservative for a clobber.  These must stay last:
    // the wide GCC has no such names.
    {{"fr4R"}, "fr4"}, {{"fr5R"}, "fr5"}, {{"fr6R"}, "fr6"},
    {{"fr7R"}, "fr7"}, {{"fr8R"}, "fr8"}, {{"fr9R"}, "fr9"},
    {{"fr10R"}, "fr10"}, {{"fr11R"}, "fr11"}, {{"fr12R"}, "fr12"},
    {{"fr13R"}, "fr13"}, {{"fr14R"}, "fr14"}, {{"fr15R"}, "fr15"},
    {{"fr16R"}, "fr16"}, {{"fr17R"}, "fr17"}, {{"fr18R"}, "fr18"},
    {{"fr19R"}, "fr19"}, {{"fr20R"}, "fr20"}, {{"fr21R"}, "fr21"},
    {{"fr22R"}, "fr22"}, {{"fr23R"}, "fr23"}, {{"fr24R"}, "fr24"},
    {{"fr25R"}, "fr25"}, {{"fr26R"}, "fr26"}, {{"fr27R"}, "fr27"},
    {{"fr28R"}, "fr28"}, {{"fr29R"}, "fr29"}, {{"fr30R"}, "fr30"},
    {{"fr31R"}, "fr31"},
};
// clang-format on

ArrayRef<TargetInfo::GCCRegAlias> PARISCTargetInfo::getGCCRegAliases() const {
  ArrayRef<TargetInfo::GCCRegAlias> Aliases(GCCRegAliases);
  if (getTriple().getArch() == llvm::Triple::hppa64)
    return Aliases.drop_back(28); // fr4R-fr31R
  return Aliases;
}

bool PARISCTargetInfo::isValidCPUName(StringRef Name) const {
  const PARISCCPUInfo *Info = findCPU(Name);
  if (!Info)
    return false;
  // The wide ABI requires PA-RISC 2.0 hardware.
  if (getTriple().getArch() == llvm::Triple::hppa64 && !Info->IsPA20)
    return false;
  return true;
}

void PARISCTargetInfo::fillValidCPUList(
    SmallVectorImpl<StringRef> &Values) const {
  for (const PARISCCPUInfo &Info : CPUInfo)
    if (isValidCPUName(Info.Name))
      Values.push_back(Info.Name);
}

bool PARISCTargetInfo::setCPU(StringRef Name) {
  if (!isValidCPUName(Name))
    return false;
  CPU = Name.str();
  HasPA20 = findCPU(Name)->IsPA20;
  return true;
}

bool PARISCTargetInfo::initFeatureMap(
    llvm::StringMap<bool> &Features, DiagnosticsEngine &Diags, StringRef CPU,
    const std::vector<std::string> &FeaturesVec) const {
  if (const PARISCCPUInfo *Info = findCPU(CPU); Info && Info->IsPA20)
    Features["pa20"] = true;
  return TargetInfo::initFeatureMap(Features, Diags, CPU, FeaturesVec);
}

bool PARISCTargetInfo::handleTargetFeatures(std::vector<std::string> &Features,
                                            DiagnosticsEngine &Diags) {
  for (StringRef Feature : Features) {
    if (Feature == "+pa20")
      HasPA20 = true;
    else if (Feature == "-pa20")
      HasPA20 = false;
    else if (Feature == "+soft-float")
      SoftFloat = true;
    else if (Feature == "-soft-float")
      SoftFloat = false;
  }
  return true;
}

bool PARISCTargetInfo::hasFeature(StringRef Feature) const {
  return llvm::StringSwitch<bool>(Feature)
      .Case("hppa", true)
      .Case("pa20", HasPA20)
      .Case("soft-float", SoftFloat)
      .Default(false);
}

void PARISCTargetInfo::getTargetDefines(const LangOptions &Opts,
                                        MacroBuilder &Builder) const {
  Builder.defineMacro("__hppa__");
  Builder.defineMacro("__hppa");
  Builder.defineMacro("__PA_RISC__");
  Builder.defineMacro("_PA_RISC_");

  if (getTriple().getArch() == llvm::Triple::hppa64) {
    // PA-RISC 2.0 wide, LP64.
    Builder.defineMacro("__hppa64__");
    Builder.defineMacro("__LP64__");
    Builder.defineMacro("_LP64");
  }

  // The architecture level follows the selected processor, as it does for
  // GCC's -march=/-mschedule= pair, rather than the triple alone.
  if (HasPA20) {
    Builder.defineMacro("__hppa2_0__");
    Builder.defineMacro("__PA_RISC2_0__");
    Builder.defineMacro("_PA_RISC2_0");
  } else {
    // PA-RISC 1.1 is the baseline supported by most Linux/hppa binaries.
    Builder.defineMacro("__hppa1_1__");
    Builder.defineMacro("_HPPA_1_1");
    Builder.defineMacro("_PA_RISC1_1");
  }

  // GCC's -mdisable-fpregs and -msoft-float.
  if (SoftFloat)
    Builder.defineMacro("__SOFTFP__");

  // libgcc has a __sync compare-and-swap of each size.
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_2");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_4");
  Builder.defineMacro("__GCC_HAVE_SYNC_COMPARE_AND_SWAP_8");
}
