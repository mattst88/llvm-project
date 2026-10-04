//===-- lldb-hppa-register-enums.h ------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_PLUGINS_PROCESS_UTILITY_LLDB_HPPA_REGISTER_ENUMS_H
#define LLDB_SOURCE_PLUGINS_PROCESS_UTILITY_LLDB_HPPA_REGISTER_ENUMS_H

namespace lldb_private {

// Internal codes for all hppa registers (RegisterKind == eRegisterKindLLDB).
enum {
  k_first_gpr_hppa = 0,
  gpr_r0_hppa = k_first_gpr_hppa,
  gpr_r1_hppa,
  gpr_r2_hppa,
  gpr_r3_hppa,
  gpr_r4_hppa,
  gpr_r5_hppa,
  gpr_r6_hppa,
  gpr_r7_hppa,
  gpr_r8_hppa,
  gpr_r9_hppa,
  gpr_r10_hppa,
  gpr_r11_hppa,
  gpr_r12_hppa,
  gpr_r13_hppa,
  gpr_r14_hppa,
  gpr_r15_hppa,
  gpr_r16_hppa,
  gpr_r17_hppa,
  gpr_r18_hppa,
  gpr_r19_hppa,
  gpr_r20_hppa,
  gpr_r21_hppa,
  gpr_r22_hppa,
  gpr_r23_hppa,
  gpr_r24_hppa,
  gpr_r25_hppa,
  gpr_r26_hppa,
  gpr_r27_hppa,
  gpr_r28_hppa,
  gpr_r29_hppa,
  gpr_r30_hppa,
  gpr_r31_hppa,
  gpr_sar_hppa,
  gpr_pc_hppa,
  k_last_gpr_hppa = gpr_pc_hppa,

  k_num_registers_hppa,
  k_num_gpr_registers_hppa = k_last_gpr_hppa - k_first_gpr_hppa + 1,
};

} // namespace lldb_private

#endif // LLDB_SOURCE_PLUGINS_PROCESS_UTILITY_LLDB_HPPA_REGISTER_ENUMS_H
