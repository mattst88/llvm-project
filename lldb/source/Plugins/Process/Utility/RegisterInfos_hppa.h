//===-- RegisterInfos_hppa.h ------------------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include <cstddef>

#include "llvm/Support/Compiler.h"

#ifdef DECLARE_REGISTER_INFOS_HPPA_STRUCT

// A PA-RISC core note (struct user_regs_struct) begins with the 32 general
// registers, then the 8 space registers, then iaoq[2], iasq[2], and the
// control registers sar, iir, isr, ior and ipsw.  Of those only two are
// described here: iaoq[0], the address of the instruction that was about to
// run, which serves as the pc, and %sar.
#define GPR_OFFSET(idx) ((idx) * 4)
#define SR_OFFSET (32 * 4)
#define IAOQ_OFFSET (SR_OFFSET + 8 * 4)
#define IASQ_OFFSET (IAOQ_OFFSET + 2 * 4)
#define PC_OFFSET (IAOQ_OFFSET + 0)
#define SAR_OFFSET (IASQ_OFFSET + 2 * 4)

// gcc numbers the general registers 0-31 everywhere, but %sar differently in
// unwind and debug information: its CFA column is 88, one past the
// floating-point register halves, while debug information calls it 32 and
// gives 88 to %fr12L.  89 is the alternate return column that unwind
// information for signal frames uses for the interrupted pc.  See
// PARISCRegisterInfo.td.
#define dwarf_gpr(num) (num)
#define ehframe_sar_hppa 88
#define dwarf_sar_hppa 32
#define dwarf_pc_hppa 89

// RegisterKind: EHFrame, DWARF, Generic, Process Plugin, LLDB

#define DEFINE_GPR(name, num, alt, generic)                                    \
  {                                                                            \
      #name,                                                                   \
      alt,                                                                     \
      4,                                                                       \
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
      4,                                                                       \
      offset,                                                                  \
      lldb::eEncodingUint,                                                     \
      lldb::eFormatHex,                                                        \
      {ehnum, dwarfnum, generic, LLDB_INVALID_REGNUM, gpr_##name##_hppa},      \
      nullptr,                                                                 \
      nullptr,                                                                 \
      nullptr,                                                                 \
  }

static lldb_private::RegisterInfo g_register_infos_hppa[] = {
    // %r0 reads as zero.  %r2 is the return pointer, %r27 the data pointer and
    // %r30 the stack pointer -- which grows towards higher addresses.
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
    DEFINE_GPR(r19, 19, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r20, 20, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r21, 21, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r22, 22, nullptr, LLDB_INVALID_REGNUM),
    DEFINE_GPR(r23, 23, "arg3", LLDB_REGNUM_GENERIC_ARG4),
    DEFINE_GPR(r24, 24, "arg2", LLDB_REGNUM_GENERIC_ARG3),
    DEFINE_GPR(r25, 25, "arg1", LLDB_REGNUM_GENERIC_ARG2),
    DEFINE_GPR(r26, 26, "arg0", LLDB_REGNUM_GENERIC_ARG1),
    DEFINE_GPR(r27, 27, "dp", LLDB_INVALID_REGNUM),
    DEFINE_GPR(r28, 28, "ret0", LLDB_INVALID_REGNUM),
    DEFINE_GPR(r29, 29, "ret1", LLDB_INVALID_REGNUM),
    DEFINE_GPR(r30, 30, "sp", LLDB_REGNUM_GENERIC_SP),
    DEFINE_GPR(r31, 31, "mrp", LLDB_INVALID_REGNUM),
    DEFINE_SPECIAL(sar, SAR_OFFSET, ehframe_sar_hppa, dwarf_sar_hppa,
                   LLDB_INVALID_REGNUM),
    DEFINE_SPECIAL(pc, PC_OFFSET, dwarf_pc_hppa, dwarf_pc_hppa,
                   LLDB_REGNUM_GENERIC_PC),
};

static_assert((sizeof(g_register_infos_hppa) /
               sizeof(g_register_infos_hppa[0])) == k_num_registers_hppa,
              "g_register_infos_hppa has wrong number of register infos");

#undef GPR_OFFSET
#undef SR_OFFSET
#undef IAOQ_OFFSET
#undef IASQ_OFFSET
#undef PC_OFFSET
#undef SAR_OFFSET
#undef DEFINE_GPR
#undef DEFINE_SPECIAL

#endif // DECLARE_REGISTER_INFOS_HPPA_STRUCT
