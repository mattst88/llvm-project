//===-- RegisterInfos_hppa64.h ----------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <cstddef>

#include "llvm/Support/Compiler.h"

#ifdef DECLARE_REGISTER_INFOS_HPPA64_STRUCT

// The wide ABI's core note has the same shape as the narrow one -- struct
// user_regs_struct is gr[32], sr[8], iaoq[2], iasq[2], then sar and the other
// control registers -- but every member is eight bytes wide.
#define GPR_OFFSET(idx) ((idx) * 8)
#define SR_OFFSET (32 * 8)
#define IAOQ_OFFSET (SR_OFFSET + 8 * 8)
#define IASQ_OFFSET (IAOQ_OFFSET + 2 * 8)
#define PC_OFFSET (IAOQ_OFFSET + 0)
#define SAR_OFFSET (IASQ_OFFSET + 2 * 8)

// The wide ABI's CFA columns are gcc's register numbers
// (gcc/config/pa/pa64-regs.h): 0-31 for the general registers, 32-59 for
// %fr4-%fr31, 60 for %sar, and 61 for the alternate return column used for
// the interrupted pc.  Debug information numbers %sar 32 instead, and the
// floating-point registers from 72.  See PARISCRegisterInfo.td.
#define dwarf_gpr(num) (num)
#define ehframe_sar_hppa64 60
#define dwarf_sar_hppa64 32
#define dwarf_pc_hppa64 61

// RegisterKind: EHFrame, DWARF, Generic, Process Plugin, LLDB

#define DEFINE_GPR(name, num, alt, generic)                                    \
  {                                                                            \
      #name,                                                                   \
      alt,                                                                     \
      8,                                                                       \
      GPR_OFFSET(num),                                                         \
      lldb::eEncodingUint,                                                     \
      lldb::eFormatHex,                                                        \
      {dwarf_gpr(num), dwarf_gpr(num), generic, LLDB_INVALID_REGNUM,           \
       gpr_##name##_hppa},                                                     \
      nullptr,                                                                 \
      nullptr,                                                                 \
      nullptr,                                                                 \
  }

#define DEFINE_SPECIAL(name, offset, ehnum, dwarfnum, generic)                 \
  {                                                                            \
      #name,                                                                   \
      nullptr,                                                                 \
      8,                                                                       \
      offset,                                                                  \
      lldb::eEncodingUint,                                                     \
      lldb::eFormatHex,                                                        \
      {ehnum, dwarfnum, generic, LLDB_INVALID_REGNUM, gpr_##name##_hppa},      \
      nullptr,                                                                 \
      nullptr,                                                                 \
      nullptr,                                                                 \
  }

static lldb_private::RegisterInfo g_register_infos_hppa64[] = {
    // The wide ABI passes eight arguments in %r26 down to %r19, returns in
    // %r28 alone, and keeps the global data pointer in %r27.
    DEFINE_GPR(r0, 0, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r1, 1, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r2, 2, "rp", LLDB_REGNUM_GENERIC_RA),
    DEFINE_GPR(r3, 3, nullptr, LLDB_REGNUM_GENERIC_FP),
    DEFINE_GPR(r4, 4, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r5, 5, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r6, 6, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r7, 7, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r8, 8, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r9, 9, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r10, 10, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r11, 11, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r12, 12, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r13, 13, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r14, 14, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r15, 15, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r16, 16, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r17, 17, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r18, 18, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r19, 19, "arg7", LLDB_REGNUM_GENERIC_ARG8),
    DEFINE_GPR(r20, 20, "arg6", LLDB_REGNUM_GENERIC_ARG7),
    DEFINE_GPR(r21, 21, "arg5", LLDB_REGNUM_GENERIC_ARG6),
    DEFINE_GPR(r22, 22, "arg4", LLDB_REGNUM_GENERIC_ARG5),
    DEFINE_GPR(r23, 23, "arg3", LLDB_REGNUM_GENERIC_ARG4),
    DEFINE_GPR(r24, 24, "arg2", LLDB_REGNUM_GENERIC_ARG3),
    DEFINE_GPR(r25, 25, "arg1", LLDB_REGNUM_GENERIC_ARG2),
    DEFINE_GPR(r26, 26, "arg0", LLDB_REGNUM_GENERIC_ARG1),
    DEFINE_GPR(r27, 27, "dp", LLDB_INVALID_REGNUM),
    DEFINE_GPR(r28, 28, "ret0", LLDB_INVALID_REGNUM),
    DEFINE_GPR(r29, 29, "ret1", LLDB_INVALID_REGNUM),
    DEFINE_GPR(r30, 30, "sp", LLDB_REGNUM_GENERIC_SP),
    DEFINE_GPR(r31, 31, "mrp", LLDB_INVALID_REGNUM),
    DEFINE_SPECIAL(sar, SAR_OFFSET, ehframe_sar_hppa64, dwarf_sar_hppa64,
                   LLDB_INVALID_REGNUM),
    DEFINE_SPECIAL(pc, PC_OFFSET, dwarf_pc_hppa64, dwarf_pc_hppa64,
                   LLDB_REGNUM_GENERIC_PC),
};

static_assert((sizeof(g_register_infos_hppa64) /
               sizeof(g_register_infos_hppa64[0])) == k_num_registers_hppa,
              "g_register_infos_hppa64 has wrong number of register infos");

#undef GPR_OFFSET
#undef SR_OFFSET
#undef IAOQ_OFFSET
#undef IASQ_OFFSET
#undef PC_OFFSET
#undef SAR_OFFSET
#undef DEFINE_GPR
#undef DEFINE_SPECIAL

#endif // DECLARE_REGISTER_INFOS_HPPA64_STRUCT
