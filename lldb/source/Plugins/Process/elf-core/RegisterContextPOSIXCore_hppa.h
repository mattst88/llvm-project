//===-- RegisterContextPOSIXCore_hppa.h -------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLDB_SOURCE_PLUGINS_PROCESS_ELF_CORE_REGISTERCONTEXTPOSIXCORE_HPPA_H
#define LLDB_SOURCE_PLUGINS_PROCESS_ELF_CORE_REGISTERCONTEXTPOSIXCORE_HPPA_H

#include "Plugins/Process/Utility/RegisterInfoInterface.h"
#include "lldb/Target/RegisterContext.h"
#include "lldb/Utility/DataExtractor.h"

#include <cstdint>
#include <memory>
#include <vector>

/// Reads PA-RISC registers out of a core file's NT_PRSTATUS note.
///
/// PA-RISC has no separate floating-point note that LLDB understands yet, and
/// the general registers are all that the register info describes, so this
/// serves the whole register set directly rather than deriving from a
/// RegisterContextPOSIX_* split into GPR and FPR halves.
class RegisterContextCorePOSIX_hppa : public lldb_private::RegisterContext {
public:
  RegisterContextCorePOSIX_hppa(
      lldb_private::Thread &thread,
      lldb_private::RegisterInfoInterface *register_info,
      const lldb_private::DataExtractor &gpregset);

  void InvalidateAllRegisters() override {}

  size_t GetRegisterCount() override;

  const lldb_private::RegisterInfo *GetRegisterInfoAtIndex(size_t reg) override;

  size_t GetRegisterSetCount() override;

  const lldb_private::RegisterSet *GetRegisterSet(size_t set) override;

  bool ReadRegister(const lldb_private::RegisterInfo *reg_info,
                    lldb_private::RegisterValue &value) override;

  bool WriteRegister(const lldb_private::RegisterInfo *reg_info,
                     const lldb_private::RegisterValue &value) override;

private:
  std::unique_ptr<lldb_private::RegisterInfoInterface> m_register_info_up;
  lldb_private::DataExtractor m_gpr;
  /// The register numbers making up the one set, which the set points at.
  std::vector<uint32_t> m_reg_nums;
  lldb_private::RegisterSet m_reg_set;
};

#endif // LLDB_SOURCE_PLUGINS_PROCESS_ELF_CORE_REGISTERCONTEXTPOSIXCORE_HPPA_H
