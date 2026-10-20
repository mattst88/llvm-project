//===- AlphaMachineFunctionInfo.h - Alpha machine function info -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_ALPHA_ALPHAMACHINEFUNCTIONINFO_H
#define LLVM_LIB_TARGET_ALPHA_ALPHAMACHINEFUNCTIONINFO_H

#include "llvm/ADT/SmallSet.h"
#include "llvm/CodeGen/MIRYamlMapping.h"
#include "llvm/CodeGen/MachineFunction.h"
#include <optional>

namespace llvm {

class AlphaMachineFunctionInfo;

namespace yaml {
/// The part of AlphaMachineFunctionInfo that a pass after the one that sets it
/// needs in order to generate correct code.
struct AlphaMachineFunctionInfo final : public yaml::MachineFunctionInfo {
  bool UsesGP = false;
  std::optional<FrameIndex> VarArgsFrameIndex;
  unsigned VarArgsOffset = 0;

  AlphaMachineFunctionInfo() = default;
  AlphaMachineFunctionInfo(const llvm::AlphaMachineFunctionInfo &FuncInfo,
                           const llvm::MachineFunction &MF);

  void mappingImpl(yaml::IO &YamlIO) override;
  ~AlphaMachineFunctionInfo() override = default;
};

template <> struct MappingTraits<AlphaMachineFunctionInfo> {
  static void mapping(IO &YamlIO, AlphaMachineFunctionInfo &FuncInfo) {
    YamlIO.mapOptional("usesGP", FuncInfo.UsesGP, false);
    YamlIO.mapOptional("varArgsFrameIndex", FuncInfo.VarArgsFrameIndex);
    YamlIO.mapOptional("varArgsOffset", FuncInfo.VarArgsOffset, 0u);
  }
};
} // end namespace yaml

class AlphaMachineFunctionInfo : public MachineFunctionInfo {
  /// Frame index of the 8-byte slot an integer/floating move bounces through
  /// without the FIX extension.  One slot serves every such move in the
  /// function: each is a store followed immediately by its own load, so no two
  /// are ever live at once.  -1 until the first one needs it.
  int BitcastSlotIndex = -1;

  /// Whether the function establishes and uses the global pointer ($gp),
  /// which requires an ldgp in the prologue.
  bool UsesGP = false;

  /// The virtual register holding the incoming hidden result pointer of a
  /// function returning in memory, which is returned again in $0.  0 if the
  /// function has no such argument.
  Register SRetReturnReg;

  /// Frame index of the integer register save area (the va_list base) in a
  /// variadic function.
  int VarArgsFrameIndex = 0;

  /// The initial va_list offset: the number of bytes of named arguments.
  unsigned VarArgsOffset = 0;

  /// Frame index of the slot holding the caller's frame pointer ($15), used
  /// only when the function needs a frame pointer.  -1 if none.
  int FramePointerSaveIndex = -1;

  /// The virtual registers that receive an integer argument of 32 bits or
  /// fewer that the caller sign-extended, as the ABI has it pass every one
  /// marked signext.
  SmallSet<Register, 8> SExt32Registers;

public:
  AlphaMachineFunctionInfo() = default;
  AlphaMachineFunctionInfo(const Function &F, const TargetSubtargetInfo *STI) {}

  int getBitcastSlotIndex() const { return BitcastSlotIndex; }
  void setBitcastSlotIndex(int FI) { BitcastSlotIndex = FI; }

  bool usesGP() const { return UsesGP; }
  void setUsesGP(bool U = true) { UsesGP = U; }

  Register getSRetReturnReg() const { return SRetReturnReg; }
  void setSRetReturnReg(Register R) { SRetReturnReg = R; }

  int getVarArgsFrameIndex() const { return VarArgsFrameIndex; }
  void setVarArgsFrameIndex(int FI) { VarArgsFrameIndex = FI; }

  unsigned getVarArgsOffset() const { return VarArgsOffset; }
  void setVarArgsOffset(unsigned O) { VarArgsOffset = O; }

  int getFramePointerSaveIndex() const { return FramePointerSaveIndex; }
  void setFramePointerSaveIndex(int FI) { FramePointerSaveIndex = FI; }

  void addSExt32Register(Register Reg) { SExt32Registers.insert(Reg); }
  bool isSExt32Register(Register Reg) const {
    return SExt32Registers.contains(Reg);
  }
};

} // end namespace llvm

#endif // LLVM_LIB_TARGET_ALPHA_ALPHAMACHINEFUNCTIONINFO_H
