//===-- RegisterContextLinux_hppa.cpp -------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "RegisterContextLinux_hppa.h"
#include "lldb-hppa-register-enums.h"
#include "lldb/Utility/Flags.h"
#include "lldb/lldb-defines.h"
#include <cstddef>

using namespace lldb_private;

// The register layout a PA-RISC core note uses.
#define DECLARE_REGISTER_INFOS_HPPA_STRUCT
#include "RegisterInfos_hppa.h"
#undef DECLARE_REGISTER_INFOS_HPPA_STRUCT

RegisterContextLinux_hppa::RegisterContextLinux_hppa(
    const ArchSpec &target_arch)
    : RegisterInfoInterface(target_arch) {}

size_t RegisterContextLinux_hppa::GetGPRSize() const {
  // The kernel writes ELF_NGREG (80) words, of which struct user_regs_struct
  // describes the first 49; the rest are reserved for expansion and read as
  // zero.  See arch/parisc/include/asm/elf.h.
  return 80 * 4;
}

const RegisterInfo *RegisterContextLinux_hppa::GetRegisterInfo() const {
  return g_register_infos_hppa;
}

uint32_t RegisterContextLinux_hppa::GetRegisterCount() const {
  return static_cast<uint32_t>(sizeof(g_register_infos_hppa) /
                               sizeof(g_register_infos_hppa[0]));
}
