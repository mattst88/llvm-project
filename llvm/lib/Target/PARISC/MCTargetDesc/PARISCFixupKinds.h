//===-- PARISCFixupKinds.h - PARISC fixup entries ---------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCFIXUPKINDS_H
#define LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCFIXUPKINDS_H

#include "llvm/MC/MCFixup.h"

namespace llvm {
namespace PARISC {

// This table must be in the same order as MCFixupKindInfo Infos[] in
// PARISCAsmBackend.cpp.
enum Fixups {
  // 21-bit absolute: L% modifier -> R_PARISC_DIR21L
  FIXUP_PARISC_DIR21L = FirstTargetFixupKind,
  // 14-bit absolute: R% modifier -> R_PARISC_DIR14R
  FIXUP_PARISC_DIR14R,
  // 12-bit PC-relative branch displacement (COMB) -> R_PARISC_PCREL12F
  FIXUP_PARISC_PCREL12F,
  // 17-bit PC-relative branch displacement (BL/B) -> R_PARISC_PCREL17F
  FIXUP_PARISC_PCREL17F,
  // 22-bit PC-relative branch displacement (B,L) -> R_PARISC_PCREL22F
  FIXUP_PARISC_PCREL22F,
  // 21-bit TP-relative offset for ADDIL (TLS LE) -> R_PARISC_TPREL21L
  FIXUP_PARISC_TPREL21L,
  // 14-bit TP-relative offset for LDO (TLS LE) -> R_PARISC_TPREL14R
  FIXUP_PARISC_TPREL14R,
  // 21-bit plabel address for LDIL (function pointer) -> R_PARISC_PLABEL21L
  FIXUP_PARISC_PLABEL21L,
  // 14-bit plabel address for LDO (function pointer) -> R_PARISC_PLABEL14R
  FIXUP_PARISC_PLABEL14R,
  // 21-bit GOT-indexed offset for ADDIL (function plabel via GOT) ->
  // R_PARISC_DLTIND21L
  FIXUP_PARISC_DLTIND21L,
  // 14-bit GOT-indexed offset for LDW (function plabel via GOT) ->
  // R_PARISC_DLTIND14R
  FIXUP_PARISC_DLTIND14R,
  // 17-bit absolute branch displacement (BE R%sym) -> R_PARISC_DIR17R
  FIXUP_PARISC_DIR17R,
  // 21-bit GOT-indexed TP offset for ADDIL (TLS IE) -> R_PARISC_LTOFF_TP21L
  FIXUP_PARISC_LTOFF_TP21L,
  // 14-bit GOT-indexed TP offset for LDW (TLS IE) -> R_PARISC_LTOFF_TP14R
  FIXUP_PARISC_LTOFF_TP14R,
  // TLS General-Dynamic descriptor (ADDIL/LDO) -> R_PARISC_TLS_GD21L / GD14R
  FIXUP_PARISC_TLS_GD21L,
  FIXUP_PARISC_TLS_GD14R,
  // TLS Local-Dynamic module descriptor (ADDIL/LDO) -> R_PARISC_TLS_LDM21L /
  // 14R
  FIXUP_PARISC_TLS_LDM21L,
  FIXUP_PARISC_TLS_LDM14R,
  // TLS Local-Dynamic per-variable offset (ADDIL/LDO) -> R_PARISC_TLS_LDO21L /
  // 14R
  FIXUP_PARISC_TLS_LDO21L,
  FIXUP_PARISC_TLS_LDO14R,
  // 17-bit absolute branch displacement (be sym) -> R_PARISC_DIR17F
  FIXUP_PARISC_DIR17F,
  // 14-bit absolute displacement (ldw sym(%r0)) -> R_PARISC_DIR14F
  FIXUP_PARISC_DIR14F,
  // 21-/14-bit PC-relative offset for ADDIL/LDO (a position-independent long
  // millicode call) -> R_PARISC_PCREL21L / PCREL14R
  FIXUP_PARISC_PCREL21L,
  FIXUP_PARISC_PCREL14R,
  // 21-/14-bit offset from $global$ for ADDIL/LDO (module-local data) ->
  // R_PARISC_DPREL21L / DPREL14R
  FIXUP_PARISC_DPREL21L,
  FIXUP_PARISC_DPREL14R,

  LastTargetFixupKind,
  NumTargetFixupKinds = LastTargetFixupKind - FirstTargetFixupKind
};

} // namespace PARISC
} // namespace llvm

#endif // LLVM_LIB_TARGET_PARISC_MCTARGETDESC_PARISCFIXUPKINDS_H
