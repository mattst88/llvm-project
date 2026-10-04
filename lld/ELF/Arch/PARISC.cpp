//===- PARISC.cpp ---------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// PA-RISC support.  One backend serves both the 32-bit (hppa) and the 64-bit
// wide (hppa64) ABIs: the relocation numbers are shared, the immediate
// scrambling is identical, and only the width of the data relocations and the
// register holding the data pointer differ.
//
//===----------------------------------------------------------------------===//

#include "llvm/BinaryFormat/PARISC.h"
#include "Symbols.h"
#include "SyntheticSections.h"
#include "Target.h"
#include "llvm/Support/Endian.h"

using namespace llvm;
using namespace llvm::support::endian;
using namespace llvm::ELF;
using namespace lld;
using namespace lld::elf;

namespace {
class Parisc final : public TargetInfo {
public:
  Parisc(Ctx &);
  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override;
  void relocate(uint8_t *loc, const Relocation &rel,
                uint64_t val) const override;
  void write14(uint8_t *loc, const Relocation &rel, int64_t v,
               bool whole = false) const;
  void writePlt(uint8_t *buf, const Symbol &sym,
                uint64_t pltEntryAddr) const override;
  bool needsThunk(RelExpr expr, RelType type, const InputFile *file,
                  uint64_t branchAddr, const Symbol &s,
                  int64_t a) const override;
  uint32_t getThunkSectionSpacing() const override;
  bool inBranchRange(RelType type, uint64_t src, uint64_t dst) const override;
};
} // namespace

Parisc::Parisc(Ctx &ctx) : TargetInfo(ctx) {
  copyRel = R_PARISC_COPY;
  gotRel = R_PARISC_DIR32;
  pltRel = R_PARISC_IPLT;
  relativeRel = R_PARISC_DIR32;
  symbolicRel = R_PARISC_DIR32;

  // A PA-RISC PLT entry is a plain function descriptor -- a pair of words
  // holding the target address and the data pointer -- rather than code.  The
  // code that switches %dp lives at the call site, in a stub the linker
  // synthesises, so there is no PLT header at all.
  pltEntrySize = 8;
  pltHeaderSize = 0;

  // Calls reach only +/-256KB with PCREL17F, so a large link needs
  // long-branch thunks.
  needsThunks = true;

  defaultCommonPageSize = 4096;
  defaultMaxPageSize = 0x10000;
  defaultImageBase = 0x10000;
}

RelExpr Parisc::getRelExpr(RelType type, const Symbol &s,
                           const uint8_t *loc) const {
  switch (type) {
  case R_PARISC_NONE:
    return R_NONE;
  case R_PARISC_DIR32:
  case R_PARISC_DIR21L:
  case R_PARISC_DIR14R:
  case R_PARISC_DIR14F:
  case R_PARISC_DIR17R:
  case R_PARISC_DIR17F:
  case R_PARISC_DIR64:
    return R_ABS;
  case R_PARISC_PCREL32:
  case R_PARISC_PCREL64:
  case R_PARISC_PCREL12F:
  case R_PARISC_PCREL17F:
  case R_PARISC_PCREL22F:
    return R_PC;
  // The DLT (data linkage table) is PA-RISC's GOT, addressed from the data
  // pointer.  DLTIND21L/14R are also spelled LTOFF21L/LTOFF14R.
  case R_PARISC_DLTIND21L:
  case R_PARISC_DLTIND14R:
  case R_PARISC_DLTIND14F:
    return RE_PARISC_DLT;
  case R_PARISC_TPREL21L:
  case R_PARISC_TPREL14R:
    return R_TPREL;
  case R_PARISC_LTOFF_TP21L:
  case R_PARISC_LTOFF_TP14R:
    return RE_PARISC_DLT;
  case R_PARISC_PLABEL32:
  case R_PARISC_PLABEL21L:
  case R_PARISC_PLABEL14R:
    return R_PLT;
  case R_PARISC_SEGREL32:
    return R_ABS;
  default:
    Err(ctx) << getErrorLoc(ctx, loc) << "unknown relocation (" << type.v
             << ") against symbol " << &s;
    return R_NONE;
  }
}

// A 14-bit displacement, in the format GNU ld picks from the major opcode
// (bfd_hppa_insn2fmt).  PA 2.0's doubleword loads and stores fix the low three
// bits of the field and its FP word ones the low two, so those are kept and
// the value must leave them clear; writing the whole field turned fldd into
// ldd.  A whole value (an F selector) must fit; an R part always does.  The
// wide ABI's 16-bit fields have relocations of their own, and on fourteen
// bits their encoding is this one.
void Parisc::write14(uint8_t *loc, const Relocation &rel, int64_t v,
                     bool whole) const {
  uint32_t insn = read32be(loc);
  unsigned op = insn >> 26;
  uint32_t fixed = (op == 0x14 || op == 0x1c) ? 0xe
                   : (op == 0x16 || op == 0x17 || op == 0x1e || op == 0x1f)
                       ? 0x6
                       : 0;
  if (fixed)
    checkAlignment(ctx, loc, v, (fixed >> 1) + 1, rel);
  if (whole)
    checkInt(ctx, loc, v, 14, rel);
  uint32_t mask = 0x3fff & ~fixed;
  write32be(loc,
            (insn & ~mask) |
                (PARISC::lowSignUnext(static_cast<int32_t>(v), 14) & mask));
}

void Parisc::relocate(uint8_t *loc, const Relocation &rel, uint64_t val) const {
  switch (rel.type) {
  case R_PARISC_NONE:
    break;
  case R_PARISC_DIR32:
  case R_PARISC_PLABEL32:
  case R_PARISC_SEGREL32:
    checkUInt(ctx, loc, val, 32, rel);
    write32be(loc, val);
    break;
  case R_PARISC_DIR64:
    write64be(loc, val);
    break;
  case R_PARISC_PCREL32:
  case R_PARISC_PCREL64: {
    // The PA-RISC ABI resolves a PC-relative reference as S + A - P - 8.  The
    // eight byte bias is what GNU as compensates for by storing an addend eight
    // larger than the difference the source means, and what the integrated
    // assembler adds to every PC-relative data fixup, .eh_frame included.
    uint64_t v = val - 8;
    if (rel.type == R_PARISC_PCREL64) {
      write64be(loc, v);
    } else {
      checkInt(ctx, loc, static_cast<int64_t>(v), 32, rel);
      write32be(loc, v);
    }
    break;
  }
  case R_PARISC_DIR21L:
  case R_PARISC_DLTIND21L:
  case R_PARISC_PLABEL21L:
  case R_PARISC_TPREL21L:
  case R_PARISC_LTOFF_TP21L: {
    // The high 21 bits, rounded so that the following 14-bit low part is a
    // signed offset from it.
    uint32_t high = static_cast<uint32_t>((val + 0x400) >> 11) & 0x1fffff;
    write32be(loc, (read32be(loc) & ~0x001fffff) | PARISC::assemble21(high));
    break;
  }
  case R_PARISC_DIR14R:
  case R_PARISC_DLTIND14R:
  case R_PARISC_PLABEL14R:
  case R_PARISC_TPREL14R:
  case R_PARISC_LTOFF_TP14R:
    write32be(loc,
              (read32be(loc) & ~0x00003fff) |
                  PARISC::lowSignUnext(static_cast<int32_t>(val) & 0x3fff, 14));
    break;
  case R_PARISC_DIR14F:
  case R_PARISC_DLTIND14F:
    checkInt(ctx, loc, static_cast<int64_t>(val), 14, rel);
    write32be(loc, (read32be(loc) & ~0x00003fff) | (val & 0x3fff));
    break;
  case R_PARISC_PCREL12F: {
    int64_t v = static_cast<int64_t>(val) - 8;
    checkAlignment(ctx, loc, v, 4, rel);
    checkInt(ctx, loc, v >> 2, 12, rel);
    write32be(loc, (read32be(loc) & ~0x00001ffd) | PARISC::assemble12(v >> 2));
    break;
  }
  case R_PARISC_PCREL17F: {
    int64_t v = static_cast<int64_t>(val) - 8;
    checkAlignment(ctx, loc, v, 4, rel);
    checkInt(ctx, loc, v >> 2, 17, rel);
    write32be(loc, (read32be(loc) & ~0x001f1ffd) | PARISC::assemble17(v >> 2));
    break;
  }
  case R_PARISC_DIR17R:
    // be R%sym(%srN,%rB): the eleven bits below the split, the rest being in
    // the base register from the ldil L%sym of the pair.
    write32be(loc, (read32be(loc) & ~0x001f1ffd) |
                       PARISC::assemble17((val & 0x7ff) >> 2));
    break;
  case R_PARISC_DIR17F:
    // be sym(%srN,%r0): the whole address, a signed count of words.  GNU ld
    // wraps one that does not fit.
    checkAlignment(ctx, loc, val, 4, rel);
    checkInt(ctx, loc, static_cast<int64_t>(val) >> 2, 17, rel);
    write32be(loc, (read32be(loc) & ~0x001f1ffd) |
                       PARISC::assemble17(static_cast<int64_t>(val) >> 2));
    break;
  case R_PARISC_PCREL22F: {
    int64_t v = static_cast<int64_t>(val) - 8;
    checkAlignment(ctx, loc, v, 4, rel);
    checkInt(ctx, loc, v >> 2, 22, rel);
    write32be(loc, (read32be(loc) & ~0x03ff1ffd) | PARISC::assemble22(v >> 2));
    break;
  }
  default:
    llvm_unreachable("unknown relocation");
  }
}

bool Parisc::needsThunk(RelExpr expr, RelType type, const InputFile *file,
                        uint64_t branchAddr, const Symbol &s, int64_t a) const {
  if (type != R_PARISC_PCREL12F && type != R_PARISC_PCREL17F &&
      type != R_PARISC_PCREL22F)
    return false;
  return !inBranchRange(type, branchAddr, s.getVA(ctx, a));
}

uint32_t Parisc::getThunkSectionSpacing() const {
  // PCREL17F is the shortest reach a call uses, +/-256KB.  Leave room for the
  // thunks themselves within that.
  return (256 * 1024) - 0x8000;
}

bool Parisc::inBranchRange(RelType type, uint64_t src, uint64_t dst) const {
  // The ABI resolves a PC-relative branch as S + A - P - 8, in words.
  int64_t offset = dst - src - 8;
  if (offset & 0x3)
    return false;
  int64_t words = offset >> 2;
  switch (type) {
  case R_PARISC_PCREL12F:
    return isInt<12>(words);
  case R_PARISC_PCREL17F:
    return isInt<17>(words);
  case R_PARISC_PCREL22F:
    return isInt<22>(words);
  default:
    return true;
  }
}

void Parisc::writePlt(uint8_t *buf, const Symbol &sym,
                      uint64_t pltEntryAddr) const {
  // A PLT entry is a function descriptor, not code: the first word is the
  // target address and the second the data pointer to run it with.  Both are
  // filled in by the dynamic linker through the IPLT relocation, so nothing is
  // written here.
}

void elf::setPARISCTargetInfo(Ctx &ctx) { ctx.target.reset(new Parisc(ctx)); }
