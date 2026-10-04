//===-- RegisterContextHppaTest.cpp ---------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "gtest/gtest.h"

#include "Plugins/Process/Utility/RegisterContextLinux_hppa.h"
#include "Plugins/Process/Utility/RegisterContextLinux_hppa64.h"
#include "Plugins/Process/Utility/lldb-hppa-register-enums.h"
#include "lldb/Utility/ArchSpec.h"

using namespace lldb;
using namespace lldb_private;

template <typename Context>
static const RegisterInfo *findByName(const Context &ctx,
                                      llvm::StringRef name) {
  const RegisterInfo *infos = ctx.GetRegisterInfo();
  for (uint32_t i = 0, e = ctx.GetRegisterCount(); i != e; ++i)
    if (name == infos[i].name)
      return &infos[i];
  return nullptr;
}

TEST(RegisterContextHppaTest, RegisterCount) {
  RegisterContextLinux_hppa ctx{ArchSpec("hppa-unknown-linux-gnu")};
  EXPECT_EQ(ctx.GetRegisterCount(),
            static_cast<uint32_t>(k_num_registers_hppa));
}

TEST(RegisterContextHppaTest, DwarfNumbering) {
  RegisterContextLinux_hppa ctx{ArchSpec("hppa-unknown-linux-gnu")};

  // The general registers are DWARF 0-31, numbered identically.
  const RegisterInfo *r0 = findByName(ctx, "r0");
  ASSERT_NE(r0, nullptr);
  EXPECT_EQ(r0->kinds[eRegisterKindDWARF], 0u);

  const RegisterInfo *r31 = findByName(ctx, "r31");
  ASSERT_NE(r31, nullptr);
  EXPECT_EQ(r31->kinds[eRegisterKindDWARF], 31u);

  // %sar's CFA column is 88 and the alternate return column used for the pc
  // is 89.  These follow the backend's PARISCRegisterInfo.td; if they drift
  // apart, a backtrace stops at frame zero.  Debug information numbers %sar
  // 32, as gcc's DEBUGGER_REGNO does, and uses 88 for %fr12L.
  const RegisterInfo *sar = findByName(ctx, "sar");
  ASSERT_NE(sar, nullptr);
  EXPECT_EQ(sar->kinds[eRegisterKindEHFrame], 88u);
  EXPECT_EQ(sar->kinds[eRegisterKindDWARF], 32u);

  const RegisterInfo *pc = findByName(ctx, "pc");
  ASSERT_NE(pc, nullptr);
  EXPECT_EQ(pc->kinds[eRegisterKindDWARF], 89u);
  EXPECT_EQ(pc->kinds[eRegisterKindGeneric],
            static_cast<uint32_t>(LLDB_REGNUM_GENERIC_PC));
}

TEST(RegisterContextHppaTest, NoteOffsets) {
  RegisterContextLinux_hppa ctx{ArchSpec("hppa-unknown-linux-gnu")};

  // Offsets into NT_PRSTATUS follow struct user_regs_struct: gr[32], sr[8],
  // iaoq[2], iasq[2], then sar.  Getting sar wrong reads iasq[0] instead.
  const RegisterInfo *r0 = findByName(ctx, "r0");
  ASSERT_NE(r0, nullptr);
  EXPECT_EQ(r0->byte_offset, 0u);

  const RegisterInfo *r31 = findByName(ctx, "r31");
  ASSERT_NE(r31, nullptr);
  EXPECT_EQ(r31->byte_offset, 31u * 4);

  const RegisterInfo *pc = findByName(ctx, "pc");
  ASSERT_NE(pc, nullptr);
  EXPECT_EQ(pc->byte_offset, 40u * 4);

  const RegisterInfo *sar = findByName(ctx, "sar");
  ASSERT_NE(sar, nullptr);
  EXPECT_EQ(sar->byte_offset, 44u * 4);

  // The kernel writes ELF_NGREG words, not just the described ones.
  EXPECT_EQ(ctx.GetGPRSize(), 80u * 4);
}

TEST(RegisterContextHppa64Test, RegisterCount) {
  RegisterContextLinux_hppa64 ctx{ArchSpec("hppa64-unknown-linux-gnu")};
  EXPECT_EQ(ctx.GetRegisterCount(),
            static_cast<uint32_t>(k_num_registers_hppa));
}

TEST(RegisterContextHppa64Test, DwarfNumbering) {
  RegisterContextLinux_hppa64 ctx{ArchSpec("hppa64-unknown-linux-gnu")};

  // The general registers are numbered as in the 32-bit ABI, but %sar and the
  // pc's alternate return column follow gcc's wide numbering, which counts
  // whole floating-point registers rather than halves.
  const RegisterInfo *r31 = findByName(ctx, "r31");
  ASSERT_NE(r31, nullptr);
  EXPECT_EQ(r31->kinds[eRegisterKindDWARF], 31u);

  const RegisterInfo *sar = findByName(ctx, "sar");
  ASSERT_NE(sar, nullptr);
  EXPECT_EQ(sar->kinds[eRegisterKindEHFrame], 60u);
  EXPECT_EQ(sar->kinds[eRegisterKindDWARF], 32u);

  const RegisterInfo *pc = findByName(ctx, "pc");
  ASSERT_NE(pc, nullptr);
  EXPECT_EQ(pc->kinds[eRegisterKindDWARF], 61u);
}

TEST(RegisterContextHppa64Test, NoteOffsets) {
  RegisterContextLinux_hppa64 ctx{ArchSpec("hppa64-unknown-linux-gnu")};

  // Same struct user_regs_struct shape as the narrow ABI, eight bytes a
  // member: gr[32], sr[8], iaoq[2], iasq[2], sar.
  const RegisterInfo *r0 = findByName(ctx, "r0");
  ASSERT_NE(r0, nullptr);
  EXPECT_EQ(r0->byte_offset, 0u);
  EXPECT_EQ(r0->byte_size, 8u);

  const RegisterInfo *r31 = findByName(ctx, "r31");
  ASSERT_NE(r31, nullptr);
  EXPECT_EQ(r31->byte_offset, 31u * 8);

  const RegisterInfo *pc = findByName(ctx, "pc");
  ASSERT_NE(pc, nullptr);
  EXPECT_EQ(pc->byte_offset, 40u * 8);

  const RegisterInfo *sar = findByName(ctx, "sar");
  ASSERT_NE(sar, nullptr);
  EXPECT_EQ(sar->byte_offset, 44u * 8);

  EXPECT_EQ(ctx.GetGPRSize(), 80u * 8);
}

TEST(RegisterContextHppa64Test, ArgumentRegisters) {
  RegisterContextLinux_hppa64 ctx{ArchSpec("hppa64-unknown-linux-gnu")};

  // The wide ABI passes eight arguments, in %r26 down to %r19; the narrow one
  // stops at %r23, where %r19 is instead the data pointer.
  const RegisterInfo *arg8 = findByName(ctx, "r19");
  ASSERT_NE(arg8, nullptr);
  EXPECT_EQ(arg8->kinds[eRegisterKindGeneric],
            static_cast<uint32_t>(LLDB_REGNUM_GENERIC_ARG8));

  RegisterContextLinux_hppa narrow{ArchSpec("hppa-unknown-linux-gnu")};
  const RegisterInfo *narrow_r19 = findByName(narrow, "r19");
  ASSERT_NE(narrow_r19, nullptr);
  EXPECT_EQ(narrow_r19->kinds[eRegisterKindGeneric],
            static_cast<uint32_t>(LLDB_INVALID_REGNUM));
}

TEST(RegisterContextHppaTest, GenericRegisters) {
  RegisterContextLinux_hppa ctx{ArchSpec("hppa-unknown-linux-gnu")};

  // %r30 is the stack pointer, %r2 the return pointer, %r3 the frame pointer,
  // and arguments arrive in %r26 downwards.
  const RegisterInfo *sp = findByName(ctx, "r30");
  ASSERT_NE(sp, nullptr);
  EXPECT_EQ(sp->kinds[eRegisterKindGeneric],
            static_cast<uint32_t>(LLDB_REGNUM_GENERIC_SP));

  const RegisterInfo *rp = findByName(ctx, "r2");
  ASSERT_NE(rp, nullptr);
  EXPECT_EQ(rp->kinds[eRegisterKindGeneric],
            static_cast<uint32_t>(LLDB_REGNUM_GENERIC_RA));

  const RegisterInfo *arg0 = findByName(ctx, "r26");
  ASSERT_NE(arg0, nullptr);
  EXPECT_EQ(arg0->kinds[eRegisterKindGeneric],
            static_cast<uint32_t>(LLDB_REGNUM_GENERIC_ARG1));
}
