//===-- RegisterContextPOSIXCore_hppa.cpp ---------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "RegisterContextPOSIXCore_hppa.h"

#include "lldb/Utility/DataBufferHeap.h"
#include "lldb/Utility/RegisterValue.h"

using namespace lldb;
using namespace lldb_private;

RegisterContextCorePOSIX_hppa::RegisterContextCorePOSIX_hppa(
    Thread &thread, RegisterInfoInterface *register_info,
    const DataExtractor &gpregset)
    : RegisterContext(thread, 0), m_register_info_up(register_info) {
  m_gpr = gpregset;

  // Every register described belongs to the one set, in order.
  const uint32_t count = m_register_info_up->GetRegisterCount();
  m_reg_nums.reserve(count);
  for (uint32_t i = 0; i < count; ++i)
    m_reg_nums.push_back(i);

  m_reg_set = {"General Purpose Registers", "gpr", m_reg_nums.size(),
               m_reg_nums.data()};
}

size_t RegisterContextCorePOSIX_hppa::GetRegisterCount() {
  return m_register_info_up->GetRegisterCount();
}

const RegisterInfo *
RegisterContextCorePOSIX_hppa::GetRegisterInfoAtIndex(size_t reg) {
  if (reg >= GetRegisterCount())
    return nullptr;
  return &m_register_info_up->GetRegisterInfo()[reg];
}

size_t RegisterContextCorePOSIX_hppa::GetRegisterSetCount() { return 1; }

const RegisterSet *RegisterContextCorePOSIX_hppa::GetRegisterSet(size_t set) {
  if (set != 0)
    return nullptr;
  return &m_reg_set;
}

bool RegisterContextCorePOSIX_hppa::ReadRegister(const RegisterInfo *reg_info,
                                                 RegisterValue &value) {
  if (!reg_info)
    return false;

  const uint32_t offset = reg_info->byte_offset;
  const uint32_t size = reg_info->byte_size;
  if (offset + size > m_gpr.GetByteSize())
    return false;

  // The note is big-endian, like everything else on PA-RISC; the DataExtractor
  // was created with the core file's byte order, so let it do the decoding.
  lldb::offset_t ext_offset = offset;
  uint64_t raw = m_gpr.GetMaxU64(&ext_offset, size);
  value.SetUInt(raw, size);
  return true;
}

bool RegisterContextCorePOSIX_hppa::WriteRegister(const RegisterInfo *reg_info,
                                                  const RegisterValue &value) {
  // A core file is a snapshot; its registers are not writable.
  return false;
}
