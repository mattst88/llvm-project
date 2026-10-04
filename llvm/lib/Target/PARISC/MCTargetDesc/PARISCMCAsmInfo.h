//===-- PARISCMCAsmInfo.h - PARISC Asm Info ---------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCMCASMINFO_H
#define LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCMCASMINFO_H

#include "llvm/MC/MCAsmInfoELF.h"

namespace llvm {
class Triple;
class MCTargetOptions;

class MCSpecifierExpr;
class MCStreamer;
class MCSymbol;
class raw_ostream;

class PARISCMCAsmInfo : public MCAsmInfoELF {
public:
  explicit PARISCMCAsmInfo(const Triple &TT, const MCTargetOptions &Options);

  void printSpecifierExpr(raw_ostream &OS,
                          const MCSpecifierExpr &Expr) const override;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCMCASMINFO_H
