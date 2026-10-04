//===--- parisc.h - Generic JITLink PA-RISC edge kinds ----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Generic utilities for graphs representing PA-RISC objects.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_EXECUTIONENGINE_JITLINK_PARISC_H
#define LLVM_EXECUTIONENGINE_JITLINK_PARISC_H

#include "llvm/BinaryFormat/PARISC.h"
#include "llvm/ExecutionEngine/JITLink/JITLink.h"
#include "llvm/ExecutionEngine/JITLink/TableManager.h"

namespace llvm::jitlink::parisc {

/// Represents PA-RISC fixups.
enum EdgeKind_parisc : Edge::Kind {
  /// A plain 32-bit pointer.
  Pointer32 = Edge::FirstRelocation,

  /// A plain 64-bit pointer (hppa64).
  Pointer64,

  /// A 32-bit delta.
  ///
  /// The PA-RISC linker resolves a PC-relative data reference as
  /// S + A - P - 8, so the eight byte bias is applied here.  Object files
  /// compensate by storing an addend eight larger than the difference they
  /// mean, which is what GNU as does and what PARISCMCAsmInfo's
  /// getExprForFDESymbol emits.
  Delta32,

  /// The high 21 bits of an absolute address, as taken by LDIL/ADDIL.
  ///
  /// The value stored is (S + A + 0x400) >> 11, scrambled across the
  /// instruction word.
  Dir21L,

  /// The low 14 bits of an absolute address, as taken by LDO and the
  /// long-displacement loads and stores.
  Dir14R,

  /// A 17-bit PC-relative branch displacement, as taken by BL/B.
  Branch17PCRel,

  /// A 22-bit PC-relative branch displacement, as taken by B,L.
  Branch22PCRel,

  /// A 12-bit PC-relative branch displacement, as taken by the compare and
  /// branch instructions.
  Branch12PCRel,

  /// The high 21 bits of a GOT entry's offset from the data pointer.
  GOTOffset21L,

  /// The low 14 bits of a GOT entry's offset from the data pointer.
  GOTOffset14R,

  /// Requests that a GOT entry be created for the target, and resolves to that
  /// entry's offset from the data pointer.  Lowered to GOTOffset21L.
  RequestGOTAndTransformToGOTOffset21L,

  /// As above, lowered to GOTOffset14R.
  RequestGOTAndTransformToGOTOffset14R,
};

/// Returns a string name for the given PA-RISC edge.
const char *getEdgeKindName(Edge::Kind K);

/// The eight byte bias the PA-RISC linker applies to PC-relative references.
constexpr int64_t PCRelBias = 8;

/// Apply a fixup to a 32-bit big-endian instruction word, preserving the bits
/// the field does not occupy.
inline void patchWord(char *FixupPtr, uint32_t Mask, uint32_t Value) {
  uint32_t Instr = support::endian::read32be(FixupPtr);
  Instr = (Instr & ~Mask) | (Value & Mask);
  support::endian::write32be(FixupPtr, Instr);
}

/// Apply fixup expression for edge to block content.
inline Error applyFixup(LinkGraph &G, Block &B, const Edge &E,
                        const Symbol *GOTSymbol) {
  using namespace llvm::support;

  char *BlockWorkingMem = B.getAlreadyMutableContent().data();
  char *FixupPtr = BlockWorkingMem + E.getOffset();
  orc::ExecutorAddr FixupAddress = B.getAddress() + E.getOffset();
  int64_t Addend = E.getAddend();
  Symbol &TargetSymbol = E.getTarget();
  uint64_t TargetAddress = TargetSymbol.getAddress().getValue();

  switch (E.getKind()) {
  case Pointer32: {
    uint64_t Value = TargetAddress + Addend;
    if (Value > std::numeric_limits<uint32_t>::max())
      return makeTargetOutOfRangeError(G, B, E);
    endian::write32be(FixupPtr, static_cast<uint32_t>(Value));
    break;
  }
  case Pointer64: {
    endian::write64be(FixupPtr, TargetAddress + Addend);
    break;
  }
  case Delta32: {
    // See the comment on Delta32: the linker's own resolution subtracts eight.
    int64_t Value =
        TargetAddress + Addend - FixupAddress.getValue() - PCRelBias;
    if (!isInt<32>(Value))
      return makeTargetOutOfRangeError(G, B, E);
    endian::write32be(FixupPtr, static_cast<uint32_t>(Value));
    break;
  }
  case Dir21L: {
    uint64_t Value = TargetAddress + Addend;
    uint32_t High = static_cast<uint32_t>((Value + 0x400) >> 11) & 0x1fffff;
    patchWord(FixupPtr, 0x001fffff, PARISC::assemble21(High));
    break;
  }
  case Dir14R: {
    uint64_t Value = TargetAddress + Addend;
    patchWord(FixupPtr, 0x00003fff,
              PARISC::lowSignUnext(static_cast<int32_t>(Value) & 0x3fff, 14));
    break;
  }
  case Branch12PCRel:
  case Branch17PCRel:
  case Branch22PCRel: {
    int64_t Value =
        TargetAddress + Addend - FixupAddress.getValue() - PCRelBias;
    if (Value & 0x3)
      return make_error<JITLinkError>("PA-RISC branch target is not aligned");
    int64_t WordDisp = Value >> 2;
    switch (E.getKind()) {
    case Branch12PCRel:
      if (!isInt<12>(WordDisp))
        return makeTargetOutOfRangeError(G, B, E);
      patchWord(FixupPtr, 0x00001ffd, PARISC::assemble12(WordDisp));
      break;
    case Branch17PCRel:
      if (!isInt<17>(WordDisp))
        return makeTargetOutOfRangeError(G, B, E);
      patchWord(FixupPtr, 0x001f1ffd, PARISC::assemble17(WordDisp));
      break;
    default:
      if (!isInt<22>(WordDisp))
        return makeTargetOutOfRangeError(G, B, E);
      patchWord(FixupPtr, 0x03ff1ffd, PARISC::assemble22(WordDisp));
      break;
    }
    break;
  }
  case GOTOffset21L:
  case GOTOffset14R: {
    if (!GOTSymbol)
      return make_error<JITLinkError>(
          "PA-RISC GOT-relative edge with no GOT symbol");
    int64_t Value = TargetAddress + Addend - GOTSymbol->getAddress().getValue();
    if (E.getKind() == GOTOffset21L) {
      uint32_t High = static_cast<uint32_t>((Value + 0x400) >> 11) & 0x1fffff;
      patchWord(FixupPtr, 0x001fffff, PARISC::assemble21(High));
    } else {
      // The data pointer relative window is a signed 14-bit displacement.
      if (!isInt<14>(Value))
        return makeTargetOutOfRangeError(G, B, E);
      patchWord(FixupPtr, 0x00003fff,
                PARISC::lowSignUnext(static_cast<int32_t>(Value) & 0x3fff, 14));
    }
    break;
  }
  default:
    return make_error<JITLinkError>(
        "In graph " + G.getName() + ", section " + B.getSection().getName() +
        " unsupported edge kind " + getEdgeKindName(E.getKind()));
  }

  return Error::success();
}

/// PA-RISC pointer size for the 32-bit ABI.
constexpr uint64_t PointerSize = 4;

/// Global offset table entry content, 32-bit.
extern const char NullPointerContent[PointerSize];

/// A stub is four instructions:
///   ldil L%target, %r1
///   ldo  R%target(%r1), %r1
///   bv   %r0(%r1)
///   nop
/// Unlike Alpha, PA-RISC can materialise an absolute address directly, so a
/// stub needs no GOT round trip.
constexpr size_t StubEntrySize = 16;
extern const uint8_t StubContent[StubEntrySize];

/// Creates a GOT entry with the default pointer content.
inline Symbol &createAnonymousPointer(LinkGraph &G, Section &PointerSection,
                                      Symbol *InitialTarget = nullptr,
                                      uint64_t InitialAddend = 0) {
  auto &B = G.createContentBlock(PointerSection, NullPointerContent,
                                 orc::ExecutorAddr(), PointerSize, 0);
  if (InitialTarget)
    B.addEdge(Pointer32, 0, *InitialTarget, InitialAddend);
  return G.addAnonymousSymbol(B, 0, PointerSize, false, false);
}

/// Create a jump stub that transfers control to the given target.
inline Block &createPointerJumpStubBlock(LinkGraph &G, Section &StubSection,
                                         Symbol &PointerSymbol) {
  auto &B = G.createContentBlock(
      StubSection, ArrayRef<char>((const char *)StubContent, StubEntrySize),
      orc::ExecutorAddr(), 4, 0);
  B.addEdge(Dir21L, 0, PointerSymbol, 0);
  B.addEdge(Dir14R, 4, PointerSymbol, 0);
  return B;
}

/// Global Offset Table Builder.
///
/// PA-RISC addresses a GOT entry as a signed 14-bit displacement from the data
/// pointer, so the whole table has to sit within a +/-8KB window of it.  That
/// is far tighter than most targets; an object needing more entries than fit
/// will report the overflow from applyFixup rather than silently truncating.
class GOTTableManager : public TableManager<GOTTableManager> {
public:
  static StringRef getSectionName() { return "$__GOT"; }

  bool visitEdge(LinkGraph &G, Block *B, Edge &E) {
    Edge::Kind KindToSet;
    switch (E.getKind()) {
    case RequestGOTAndTransformToGOTOffset21L:
      KindToSet = GOTOffset21L;
      break;
    case RequestGOTAndTransformToGOTOffset14R:
      KindToSet = GOTOffset14R;
      break;
    default:
      return false;
    }
    E.setKind(KindToSet);
    E.setTarget(getEntryForTarget(G, E.getTarget()));
    return true;
  }

  Symbol &createEntry(LinkGraph &G, Symbol &Target) {
    return createAnonymousPointer(G, getGOTSection(G), &Target);
  }

private:
  Section &getGOTSection(LinkGraph &G) {
    if (!GOTSection)
      GOTSection = &G.createSection(getSectionName(), orc::MemProt::Read);
    return *GOTSection;
  }

  Section *GOTSection = nullptr;
};

/// PA-RISC stub builder.
class StubTableManager : public TableManager<StubTableManager> {
public:
  static StringRef getSectionName() { return "$__STUBS"; }

  bool visitEdge(LinkGraph &G, Block *B, Edge &E) { return false; }

  Symbol &createEntry(LinkGraph &G, Symbol &Target) {
    auto &StubContentBlock =
        createPointerJumpStubBlock(G, getStubsSection(G), Target);
    return G.addAnonymousSymbol(StubContentBlock, 0, StubEntrySize, true,
                                false);
  }

private:
  Section &getStubsSection(LinkGraph &G) {
    if (!StubsSection)
      StubsSection = &G.createSection(getSectionName(),
                                      orc::MemProt::Read | orc::MemProt::Exec);
    return *StubsSection;
  }

  Section *StubsSection = nullptr;
};

} // namespace llvm::jitlink::parisc

#endif // LLVM_EXECUTIONENGINE_JITLINK_PARISC_H
