//===-- ABISysV_hppa.cpp --------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ABISysV_hppa.h"

#include "lldb/Core/PluginManager.h"
#include "lldb/Core/Value.h"
#include "lldb/Symbol/UnwindPlan.h"
#include "lldb/Target/Process.h"
#include "lldb/Target/RegisterContext.h"
#include "lldb/Target/Thread.h"
#include "lldb/Utility/LLDBLog.h"
#include "lldb/Utility/Log.h"
#include "lldb/Utility/RegisterValue.h"
#include "lldb/ValueObject/ValueObjectConstResult.h"

using namespace lldb;
using namespace lldb_private;

LLDB_PLUGIN_DEFINE_ADV(ABISysV_hppa, ABIPARISC)

// The 32-bit PA-RISC ABI passes the first four words of arguments in %r26
// through %r23, decreasing, and returns in %r28 (with %r29 holding the low
// word of a 64-bit value).  %r2 is the return pointer, %r30 the stack pointer,
// %r27 the data pointer, and %r3 through %r18 are callee-saved.
//
// The stack grows towards *higher* addresses, which is why the frame rules
// below add rather than subtract, and why the return pointer is found at a
// negative offset from the incoming stack pointer: the callee writes it into
// the caller's frame marker.
enum dwarf_regnums {
  dwarf_r0 = 0,
  dwarf_r2 = 2,
  dwarf_r3 = 3,
  dwarf_r19 = 19,
  dwarf_r23 = 23,
  dwarf_r24 = 24,
  dwarf_r25 = 25,
  dwarf_r26 = 26,
  dwarf_r28 = 28,
  dwarf_r29 = 29,
  dwarf_r30 = 30,
  dwarf_r31 = 31,
  dwarf_sar = 32,
  dwarf_pc = 89,
};

// The callee saves the return pointer into the caller's frame marker, twenty
// bytes below the incoming stack pointer.
static const int32_t k_rp_frame_marker_offset = -20;

size_t ABISysV_hppa::GetRedZoneSize() const {
  // PA-RISC has no red zone: the frame marker below the stack pointer belongs
  // to the caller, not to scratch use by the callee.
  return 0;
}

ABISP ABISysV_hppa::CreateInstance(ProcessSP process_sp, const ArchSpec &arch) {
  if (arch.GetTriple().getArch() == llvm::Triple::hppa)
    return ABISP(
        new ABISysV_hppa(std::move(process_sp), MakeMCRegisterInfo(arch)));
  return ABISP();
}

bool ABISysV_hppa::PrepareTrivialCall(Thread &thread, addr_t sp,
                                      addr_t func_addr, addr_t return_addr,
                                      llvm::ArrayRef<addr_t> args) const {
  // Calling a function in the inferior needs the callee's procedure label
  // resolved and %r19 set up from it, which is not implemented yet.
  return false;
}

bool ABISysV_hppa::GetArgumentValues(Thread &thread, ValueList &values) const {
  return false;
}

Status ABISysV_hppa::SetReturnValueObject(StackFrameSP &frame_sp,
                                          ValueObjectSP &new_value_sp) {
  Status error;
  error = Status::FromErrorString(
      "Setting a return value is not supported on PA-RISC");
  return error;
}

ValueObjectSP ABISysV_hppa::GetReturnValueObjectImpl(
    Thread &thread, CompilerType &return_compiler_type) const {
  ValueObjectSP return_valobj_sp;
  if (!return_compiler_type)
    return return_valobj_sp;

  RegisterContext *reg_ctx = thread.GetRegisterContext().get();
  if (!reg_ctx)
    return return_valobj_sp;

  const RegisterInfo *r28_info = reg_ctx->GetRegisterInfoByName("r28", 0);
  if (!r28_info)
    return return_valobj_sp;

  auto byte_size_or_err = return_compiler_type.GetByteSize(&thread);
  if (!byte_size_or_err) {
    llvm::consumeError(byte_size_or_err.takeError());
    return return_valobj_sp;
  }
  uint64_t byte_size = *byte_size_or_err;

  Value value;
  value.SetCompilerType(return_compiler_type);

  bool is_signed = false;
  if (!return_compiler_type.IsIntegerOrEnumerationType(is_signed) &&
      !return_compiler_type.IsPointerType())
    return return_valobj_sp;

  uint64_t raw = reg_ctx->ReadRegisterAsUnsigned(r28_info, 0);
  switch (byte_size) {
  case 1:
    value.GetScalar() = static_cast<uint8_t>(raw);
    break;
  case 2:
    value.GetScalar() = static_cast<uint16_t>(raw);
    break;
  case 4:
    value.GetScalar() = static_cast<uint32_t>(raw);
    break;
  case 8: {
    // A doubleword comes back in the pair (%r28, %r29), most significant word
    // first -- this is a big-endian target.
    const RegisterInfo *r29_info = reg_ctx->GetRegisterInfoByName("r29", 0);
    if (!r29_info)
      return return_valobj_sp;
    uint64_t lo = reg_ctx->ReadRegisterAsUnsigned(r29_info, 0);
    value.GetScalar() =
        (static_cast<uint64_t>(static_cast<uint32_t>(raw)) << 32) |
        static_cast<uint32_t>(lo);
    break;
  }
  default:
    return return_valobj_sp;
  }

  value.SetValueType(Value::ValueType::Scalar);
  return_valobj_sp = ValueObjectConstResult::Create(
      thread.GetStackFrameAtIndex(0).get(), value, ConstString(""));
  return return_valobj_sp;
}

UnwindPlanSP ABISysV_hppa::CreateFunctionEntryUnwindPlan() {
  UnwindPlanSP plan_sp = std::make_shared<UnwindPlan>(eRegisterKindDWARF);
  UnwindPlan &unwind_plan = *plan_sp;

  UnwindPlan::Row row;

  // At the entry to a function the canonical frame address is the incoming
  // stack pointer, and the return pointer is still live in %r2.
  row.GetCFAValue().SetIsRegisterPlusOffset(dwarf_r30, 0);
  row.SetRegisterLocationToRegister(dwarf_pc, dwarf_r2, true);

  unwind_plan.AppendRow(std::move(row));
  unwind_plan.SetSourceName("hppa at-func-entry default");
  unwind_plan.SetSourcedFromCompiler(eLazyBoolNo);
  unwind_plan.SetUnwindPlanValidAtAllInstructions(eLazyBoolNo);
  unwind_plan.SetUnwindPlanForSignalTrap(eLazyBoolNo);
  return plan_sp;
}

UnwindPlanSP ABISysV_hppa::CreateDefaultUnwindPlan() {
  UnwindPlanSP plan_sp = std::make_shared<UnwindPlan>(eRegisterKindDWARF);
  UnwindPlan &unwind_plan = *plan_sp;

  UnwindPlan::Row row;

  // Without unwind information the best that can be done is to assume a frame
  // pointer in %r3 and the return pointer saved in the caller's frame marker,
  // twenty bytes below the frame's own stack pointer.  Because the stack grows
  // upwards, the caller's stack pointer is *below* this frame's.
  row.GetCFAValue().SetIsRegisterPlusOffset(dwarf_r3, 0);
  row.SetOffset(0);
  // A default plan describes nothing beyond what is set here, so anything not
  // named must be reported as undefined rather than as unchanged; the unwinder
  // asserts on a default plan that leaves this unset.
  row.SetUnspecifiedRegistersAreUndefined(true);
  row.SetRegisterLocationToAtCFAPlusOffset(dwarf_pc, k_rp_frame_marker_offset,
                                           true);
  row.SetRegisterLocationToIsCFAPlusOffset(dwarf_r30, 0, true);

  unwind_plan.AppendRow(std::move(row));
  unwind_plan.SetSourceName("hppa default unwind plan");
  unwind_plan.SetSourcedFromCompiler(eLazyBoolNo);
  unwind_plan.SetUnwindPlanValidAtAllInstructions(eLazyBoolNo);
  unwind_plan.SetUnwindPlanForSignalTrap(eLazyBoolNo);
  return plan_sp;
}

bool ABISysV_hppa::RegisterIsVolatile(const RegisterInfo *reg_info) {
  if (!reg_info)
    return false;

  // %r3 through %r18 are callee-saved; everything else a caller must assume is
  // clobbered.  %r19 is the data pointer in the narrow ABI and is reloaded by
  // the caller after a call, so it counts as volatile here.
  const char *name = reg_info->name;
  if (!name)
    return true;

  if (name[0] == 'r') {
    uint32_t num = 0;
    if (!llvm::StringRef(name + 1).getAsInteger(10, num))
      return !(num >= 3 && num <= 18);
  }
  return true;
}

const RegisterInfo *ABISysV_hppa::GetRegisterInfoArray(uint32_t &count) {
  count = 0;
  return nullptr;
}

void ABISysV_hppa::Initialize() {
  PluginManager::RegisterPlugin(GetPluginNameStatic(),
                                "System V ABI for PA-RISC targets",
                                CreateInstance);
}

void ABISysV_hppa::Terminate() {
  PluginManager::UnregisterPlugin(CreateInstance);
}
