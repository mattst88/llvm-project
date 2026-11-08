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
#include "InputFiles.h"
#include "RelocScan.h"
#include "Symbols.h"
#include "SyntheticSections.h"
#include "Target.h"
#include "llvm/ADT/DenseSet.h"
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
  uint32_t calcEFlags() const override;
  RelExpr getRelExpr(RelType type, const Symbol &s,
                     const uint8_t *loc) const override;
  RelType getDynRel(RelType type) const override;
  int64_t getImplicitAddend(const uint8_t *buf, RelType type) const override;
  int64_t getPcRelBias(RelType type) const override;
  template <class ELFT, class RelTy>
  void scanSectionImpl(InputSectionBase &, Relocs<RelTy>, unsigned shard);
  void scanSection(InputSectionBase &, unsigned shard) override;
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
  pltRel = R_PARISC_IPLT;
  // Every word-sized relocation doubles in the wide ABI.
  if (ctx.arg.is64) {
    gotRel = relativeRel = symbolicRel = R_PARISC_DIR64;
    tlsModuleIndexRel = R_PARISC_TLS_DTPMOD64;
    tlsOffsetRel = R_PARISC_TLS_DTPOFF64;
    tlsGotRel = R_PARISC_TPREL64;
  } else {
    gotRel = relativeRel = symbolicRel = R_PARISC_DIR32;
    tlsModuleIndexRel = R_PARISC_TLS_DTPMOD32;
    tlsOffsetRel = R_PARISC_TLS_DTPOFF32;
    tlsGotRel = R_PARISC_TPREL32;
  }

  // A PA-RISC PLT entry is a plain function descriptor -- the target address
  // and the data pointer to run it with -- rather than code.  The code that
  // switches %dp lives at the call site, in a stub the linker synthesises, so
  // there is no PLT header at all.
  //
  // The wide ABI's descriptor is thirty-two bytes with the address at 0x10 and
  // the data pointer at 0x18; the first sixteen are not read.  That is the
  // shape the compiler generates for an indirect call -- `ldd 0x10(%rN),%r1'
  // then `bve,l (%r1)' with `ldd 0x18(%rN),%dp' in the delay slot -- and the
  // shape the kernel's Elf64_Fdesc describes.  GNU ld reaches the same layout
  // by packing address/pointer pairs and letting a descriptor's first sixteen
  // bytes overlap the previous pair; keeping them separate costs sixteen bytes
  // an entry and reads identically.
  pltEntrySize = ctx.arg.is64 ? 32 : 8;
  pltHeaderSize = 0;
  // A PLT entry is itself the descriptor its relocation fills in, so there is
  // no .got.plt.
  usesGotPlt = false;

  // Calls reach only +/-256KB with PCREL17F, so a large link needs
  // long-branch thunks.
  needsThunks = true;

  defaultCommonPageSize = 4096;
  defaultMaxPageSize = 0x10000;
  defaultImageBase = 0x10000;
}

// The architecture level lives in the ELF header's flags, and a tool that
// reads the output -- objdump, for one -- refuses to decode instructions
// without it.  Take the highest level any input asks for, the way GNU ld
// records the machine it settled on, and keep the wide bit with it.
uint32_t Parisc::calcEFlags() const {
  uint32_t arch = 0, rest = 0;
  for (InputFile *f : ctx.objectFiles) {
    uint32_t flags =
        ctx.arg.is64 ? cast<ObjFile<ELF64BE>>(f)->getObj().getHeader().e_flags
                     : cast<ObjFile<ELF32BE>>(f)->getObj().getHeader().e_flags;
    arch = std::max(arch, flags & EF_PARISC_ARCH);
    rest |= flags & (EF_PARISC_WIDE | EF_PARISC_TRAPNIL);
  }
  if (!arch)
    arch = ctx.arg.is64 ? EFA_PARISC_2_0 : EFA_PARISC_1_0;
  if (ctx.arg.is64)
    rest |= EF_PARISC_WIDE | EF_PARISC_TRAPNIL;
  return arch | rest;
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
  // A call to a function in another module goes through its PLT descriptor,
  // never through a canonical PLT entry: a function's address is its plabel,
  // so an undefined dynamic symbol must keep st_value 0 or the dynamic linker
  // binds other modules' references to the executable's descriptor.
  case R_PARISC_PCREL12F:
  case R_PARISC_PCREL17F:
  case R_PARISC_PCREL22F:
    return R_PLT_PC;
  case R_PARISC_PCREL32:
  case R_PARISC_PCREL64:
  case R_PARISC_PCREL21L:
  case R_PARISC_PCREL17R:
  case R_PARISC_PCREL14R:
  case R_PARISC_PCREL14F:
    return R_PC;
  // Straight from the data pointer, the way an incomplete executable reaches
  // its own data without a DLT slot.
  case R_PARISC_DPREL21L:
  case R_PARISC_DPREL14R:
  case R_PARISC_DPREL14F:
    return RE_PARISC_DPREL;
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
  case R_PARISC_LTOFF_TP14F:
    return RE_PARISC_DLT;
  case R_PARISC_TLS_GD21L:
  case R_PARISC_TLS_GD14R:
    return RE_PARISC_TLSGD_DLT;
  case R_PARISC_TLS_LDM21L:
  case R_PARISC_TLS_LDM14R:
    return RE_PARISC_TLSLD_DLT;
  case R_PARISC_TLS_LDO21L:
  case R_PARISC_TLS_LDO14R:
    return R_DTPREL;
  case R_PARISC_PLABEL32:
  case R_PARISC_PLABEL21L:
  case R_PARISC_PLABEL14R:
  case R_PARISC_FPTR64:
    // scanSectionImpl decides between a descriptor and a plain address; this
    // is the answer for the cases that reach here, where no descriptor is
    // wanted.
    return R_ABS;
  case R_PARISC_SEGREL32:
    return RE_PARISC_SEGREL;
  default:
    Err(ctx) << getErrorLoc(ctx, loc) << "unknown relocation (" << type.v
             << ") against symbol " << &s;
    return R_NONE;
  }
}

// A word of data the linker cannot settle keeps its own relocation for the
// dynamic linker: the address of a symbol in another module, or the label of
// a function that may not exist -- an undefined weak one, which glibc resolves
// to zero.  GNU ld does the same; a relocation within an instruction has no
// dynamic form.
int64_t Parisc::getPcRelBias(RelType type) const {
  // relocate() writes S + A - P - 8 for these; see the comment there.
  return type == R_PARISC_PCREL32 || type == R_PARISC_PCREL64 ? 8 : 0;
}

RelType Parisc::getDynRel(RelType type) const {
  if (type == symbolicRel || type == R_PARISC_PLABEL32 ||
      type == R_PARISC_FPTR64)
    return type;
  return R_PARISC_NONE;
}

// Only the relocations that name a whole word of data can carry an addend the
// linker has to read back; the rest live inside an instruction.
int64_t Parisc::getImplicitAddend(const uint8_t *buf, RelType type) const {
  switch (type) {
  case R_PARISC_NONE:
    return 0;
  case R_PARISC_DIR32:
  case R_PARISC_PLABEL32:
  case R_PARISC_SEGREL32:
  case R_PARISC_TPREL32:
  case R_PARISC_TLS_DTPMOD32:
  case R_PARISC_TLS_DTPOFF32:
    return static_cast<int32_t>(read32be(buf));
  case R_PARISC_DIR64:
  case R_PARISC_FPTR64:
  case R_PARISC_TPREL64:
  case R_PARISC_TLS_DTPMOD64:
  case R_PARISC_TLS_DTPOFF64:
    return read64be(buf);
  default:
    InternalErr(ctx, buf) << "cannot read addend for relocation " << type;
    return 0;
  }
}

// Whether a relocation names a DLT slot, and so is measured from whichever
// register holds the table's address.
static bool isDltRel(RelType type) {
  return type == R_PARISC_DLTIND21L || type == R_PARISC_LTOFF_TP21L ||
         type == R_PARISC_TLS_GD21L || type == R_PARISC_TLS_LDM21L;
}

// Whether the DLT load whose addil carries rel21, followed by rel14, can be
// relaxed to an ldo (see the DLTIND21L case below).  The symbol must sit at a
// fixed distance from $global$, which rules out a preemptible one, an absolute
// one (its address does not move with the load bias the way %r19 does), an
// ifunc and a TLS symbol, and the instructions must be exactly addil, then a
// plain ldw from %r1.
template <class ELFT, class RelTy>
static bool canRelaxDlt(Ctx &ctx, InputSectionBase &sec, Symbol &sym,
                        const RelTy &rel21, const RelTy &rel14) {
  if (!ctx.arg.relax || ctx.arg.is64)
    return false;
  if (rel14.getType(false) != R_PARISC_DLTIND14R ||
      rel14.getSymbol(false) != rel21.getSymbol(false) ||
      rel14.r_offset != rel21.r_offset + 4)
    return false;
  auto *d = dyn_cast<Defined>(&sym);
  if (!d || !d->section || sym.isPreemptible || sym.isGnuIFunc() || sym.isTls())
    return false;
  ArrayRef<uint8_t> data = sec.content();
  if (rel14.r_offset + 4 > data.size())
    return false;
  uint32_t addil = read32be(data.data() + rel21.r_offset);
  uint32_t ldw = read32be(data.data() + rel14.r_offset);
  // addil is major opcode 0x0a; ldw 0x12, with its base in bits 21-25 and a
  // space selector in bits 14-15 that an ldo has no room for.
  return (addil >> 26) == 0x0a && (ldw >> 26) == 0x12 &&
         ((ldw >> 21) & 0x1f) == 1 && ((ldw >> 14) & 3) == 0;
}

template <class ELFT, class RelTy>
void Parisc::scanSectionImpl(InputSectionBase &sec, Relocs<RelTy> rels,
                             unsigned shard) {
  RelocScan rs(ctx, &sec, shard);
  sec.relocations.reserve(rels.size());

  // The symbols whose DLT loads may be relaxed: those for which every LT'
  // and RT' half in this section is one of a pair placed back to back.  gcc
  // schedules other instructions between the two halves, and the code the
  // relaxation leaves only works if a %r1 written by a rewritten addil reaches
  // no RT' half but the one beside it, and a rewritten ldo sees no %r1 but
  // that addil's: a branch to the ldo from beside another LT' half of the
  // same symbol would bring the slot's high part instead.
  llvm::DenseSet<uint32_t> noRelax;
  if (ctx.arg.relax && !ctx.arg.is64) {
    auto pairs = [](const RelTy &hi, const RelTy &lo) {
      return hi.getType(false) == R_PARISC_DLTIND21L &&
             lo.getType(false) == R_PARISC_DLTIND14R &&
             hi.getSymbol(false) == lo.getSymbol(false) &&
             hi.r_offset + 4 == lo.r_offset;
    };
    for (auto it = rels.begin(), e = rels.end(); it != e; ++it) {
      RelType type = it->getType(false);
      if (type == R_PARISC_DLTIND21L) {
        auto next = std::next(it);
        if (next == e || !pairs(*it, *next))
          noRelax.insert(it->getSymbol(false));
      } else if (type == R_PARISC_DLTIND14R) {
        if (it == rels.begin() || !pairs(*std::prev(it), *it))
          noRelax.insert(it->getSymbol(false));
      }
    }
  }
  for (auto it = rels.begin(); it != rels.end(); ++it) {
    const RelTy &rel = *it;
    uint32_t symIdx = rel.getSymbol(false);
    Symbol &sym = sec.getFile<ELFT>()->getSymbol(symIdx);
    uint64_t offset = rel.r_offset;
    RelType type = rel.getType(false);
    if (sym.isUndefined() && symIdx != 0 &&
        rs.maybeReportUndefined(cast<Undefined>(sym), offset))
      continue;
    int64_t addend = rs.getAddend<ELFT>(rel, type);
    RelExpr expr;
    switch (type) {
    // Local exec is the only mode that names the offset directly.
    case R_PARISC_TPREL21L:
    case R_PARISC_TPREL14R:
      if (rs.checkTlsLe(offset, sym, type))
        continue;
      expr = R_TPREL;
      break;

    // Every other mode goes through the DLT.  None of them is relaxed to a
    // cheaper one: the compiler emits no marker relocation on the
    // __tls_get_addr call that general and local dynamic make, so there is no
    // way to rewrite the sequence, and initial exec loads its offset with a
    // ldw that local exec would have to turn into a ldo.
    case R_PARISC_LTOFF_TP21L:
    case R_PARISC_LTOFF_TP14R:
    case R_PARISC_LTOFF_TP14F:
      rs.handleTlsIe</*enableIeToLe=*/false>(RE_PARISC_DLT, type, offset,
                                             addend, sym);
      continue;
    case R_PARISC_TLS_GD21L:
    case R_PARISC_TLS_GD14R:
      rs.handleTlsGd(RE_PARISC_TLSGD_DLT, R_NONE, R_NONE, type, offset, addend,
                     sym);
      continue;
    case R_PARISC_TLS_LDM21L:
    case R_PARISC_TLS_LDM14R:
      // Like handleTlsLd, but without its optimization to local exec, which
      // would leave the call to __tls_get_addr behind.
      ctx.needsTlsLd.store(true, std::memory_order_relaxed);
      sec.addReloc({RE_PARISC_TLSLD_DLT, type, offset, addend, &sym});
      continue;
    case R_PARISC_TLS_LDO21L:
    case R_PARISC_TLS_LDO14R:
      expr = R_DTPREL;
      break;

    // A DLT slot holding the address of a symbol in this module holds a link
    // time constant's distance from $global$, so the load from the slot can
    // become an ldo of that distance: the pair addil LT'sym ; ldw RT'sym(%r1)
    // turns into addil LR'sym-$global$ ; ldo RR'sym-$global$(%r1), one load
    // fewer in front of every use of the address.  The pair has to be the one
    // the compiler emits back to back, so that no other instruction reads the
    // %r1 the addil writes expecting the slot's high part.
    case R_PARISC_DLTIND21L: {
      auto next = std::next(it);
      if (next != rels.end() && !noRelax.contains(symIdx) &&
          canRelaxDlt<ELFT>(ctx, sec, sym, rel, *next)) {
        int64_t nextAddend = rs.getAddend<ELFT>(*next, R_PARISC_DLTIND14R);
        if (addend == 0 && nextAddend == 0) {
          sec.addReloc({RE_PARISC_DPREL, type, offset, 0, &sym});
          sec.addReloc(
              {RE_PARISC_DPREL, R_PARISC_DLTIND14R, next->r_offset, 0, &sym});
          it = next;
          continue;
        }
      }
      expr = getRelExpr(type, sym, sec.content().data() + offset);
      break;
    }

    // A procedure label needs a descriptor -- a linker-built pair holding the
    // function's address and the data pointer to run it with -- whenever the
    // callee may belong to another module: always in position-independent
    // code, and for any preemptible symbol.  Within one module the data
    // pointer is the caller's own, so the plain address suffices; that is the
    // other of the two plabel styles the ABI allows, and what GNU ld writes
    // for a static link.
    case R_PARISC_PLABEL21L:
    case R_PARISC_PLABEL14R:
    case R_PARISC_PLABEL32:
    case R_PARISC_FPTR64:
      // An undefined symbol has no descriptor to point at: its label is zero,
      // which is what the code testing a weak function pointer expects to see.
      //
      // The wide ABI needs a descriptor even when nothing is preemptible and
      // the link is not position-independent, because there is no other form a
      // function pointer can take: code calling through one reads an address
      // from 0x10 past it and a data pointer from 0x18.  Handing it the
      // function's own address instead sends the call to whatever the first
      // few instructions of that function happen to encode.  The narrow ABI
      // does have another form -- the address itself, with the low bit set --
      // so it keeps using that here, as GNU ld does.
      if (ctx.arg.is64 && !sym.isUndefined()) {
        sym.setFlags(NEEDS_PLT);
        if (ctx.arg.isPic && type == R_PARISC_FPTR64) {
          ctx.in.relaDyn->addRelativeReloc<true>(ctx.target->relativeRel, sec,
                                                 offset, sym, addend, type,
                                                 RE_PARISC_PLABEL, shard);
          continue;
        }
        sec.addReloc({RE_PARISC_PLABEL, type, offset, addend, &sym});
        continue;
      }
      if ((ctx.arg.isPic || sym.isPreemptible) && !sym.isUndefined()) {
        sym.setFlags(NEEDS_PLT);
        if ((type == R_PARISC_PLABEL32 || type == R_PARISC_FPTR64) &&
            ctx.arg.isPic) {
          // The descriptor's own address moves with the load bias, so the word
          // holding the label needs a relative relocation on top of the IPLT
          // that fills the descriptor in.
          ctx.in.relaDyn->addRelativeReloc<true>(ctx.target->relativeRel, sec,
                                                 offset, sym, addend, type,
                                                 RE_PARISC_PLABEL, shard);
          continue;
        }
        sec.addReloc({RE_PARISC_PLABEL, type, offset, addend, &sym});
        continue;
      }
      expr = R_ABS;
      break;

    default:
      expr = getRelExpr(type, sym, sec.content().data() + offset);
      break;
    }
    rs.process(expr, type, offset, sym, addend);
  }
}

void Parisc::scanSection(InputSectionBase &sec, unsigned shard) {
  if (ctx.arg.is64)
    elf::scanSection1<Parisc, ELF64BE>(*this, sec, shard);
  else
    elf::scanSection1<Parisc, ELF32BE>(*this, sec, shard);
}

// A 14-bit displacement, in the format GNU ld picks from the major opcode
// (bfd_hppa_insn2fmt).  PA 2.0's doubleword loads and stores fix the low three
// bits of the field and its FP word ones the low two, so those are kept and
// the value must leave them clear; writing the whole field turned fldd into
// ldd.  A whole value (an F selector) must fit; an R part always does.  The
// wide ABI's 16-bit fields have relocations of their own, and on fourteen
// bits their encoding is this one.
// The selectors that name a symbol directly -- absolute, relative to the data
// pointer, or relative to the thread pointer -- are GNU's LR and RR rather
// than plain L and R: the addend is rounded to the nearest multiple of 8192
// before the high part is taken, and the low part carries the rest of it,
// which may be negative.  That lets a compiler load the high part of a
// structure's address once and reach every field within 4096 bytes of it
// from the one addil, each with an R half of its own addend.  Splitting
// S + A as a whole instead sends such a field 2048 bytes astray whenever it
// and the base of the pair straddle a multiple of 2048.
//
// The selectors that go through a linkage table slot take no addend to speak
// of and split their value as it is.
static bool usesRoundedAddend(RelType type) {
  switch (type) {
  case R_PARISC_DIR21L:
  case R_PARISC_DIR14R:
  case R_PARISC_DIR17R:
  case R_PARISC_DPREL21L:
  case R_PARISC_DPREL14R:
  case R_PARISC_TPREL21L:
  case R_PARISC_TPREL14R:
  case R_PARISC_TLS_LDO21L:
  case R_PARISC_TLS_LDO14R:
    return true;
  default:
    return false;
  }
}

// What to add to S + A so that it becomes S plus the rounded addend.
static int64_t roundAddend(const Relocation &rel) {
  if (!usesRoundedAddend(rel.type))
    return 0;
  return ((rel.addend + 0x1000) & -0x2000) - rel.addend;
}

// The R half of a pair whose whole value is val.
static int64_t lowPart(const Relocation &rel, uint64_t val) {
  int64_t round = roundAddend(rel);
  return static_cast<int64_t>((val + round) & 0x7ff) - round;
}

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
    checkUInt(ctx, loc, val, 32, rel);
    write32be(loc, val);
    break;
  // Measured from a segment base, so a symbol below the base of its kind's
  // segment (read-only data under the writable one) comes out negative.
  case R_PARISC_SEGREL32:
    checkIntUInt(ctx, loc, val, 32, rel);
    write32be(loc, val);
    break;
  // A thread-local slot the linker fills in itself: the module index, the
  // offset within that module's block, or the thread-pointer offset.  Each is
  // a plain word, and a module-relative offset may be negative.
  case R_PARISC_TPREL32:
  case R_PARISC_TLS_DTPMOD32:
  case R_PARISC_TLS_DTPOFF32:
    write32be(loc, val);
    break;
  case R_PARISC_DIR64:
  case R_PARISC_FPTR64:
  case R_PARISC_TPREL64:
  case R_PARISC_TLS_DTPMOD64:
  case R_PARISC_TLS_DTPOFF64:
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
  case R_PARISC_PCREL21L: {
    // A PC-relative pair carries the same eight byte bias as the branches.
    int64_t v = static_cast<int64_t>(val) - 8;
    uint32_t high = static_cast<uint32_t>(v >> 11) & 0x1fffff;
    write32be(loc, (read32be(loc) & ~0x001fffff) | PARISC::assemble21(high));
    break;
  }
  case R_PARISC_PCREL14R:
    write14(loc, rel, (val - 8) & 0x7ff);
    break;
  case R_PARISC_PCREL14F:
    write14(loc, rel, static_cast<int64_t>(val) - 8, /*whole=*/true);
    break;
  case R_PARISC_PCREL17R:
    write32be(loc, (read32be(loc) & ~0x001f1ffd) |
                       PARISC::assemble17(static_cast<int32_t>(val - 8) >> 2));
    break;
  case R_PARISC_DIR21L:
  case R_PARISC_DPREL21L:
  case R_PARISC_DLTIND21L:
  case R_PARISC_PLABEL21L:
  case R_PARISC_TPREL21L:
  case R_PARISC_LTOFF_TP21L:
  case R_PARISC_TLS_GD21L:
  case R_PARISC_TLS_LDM21L:
  case R_PARISC_TLS_LDO21L: {
    // Twenty-one bits above the split plus eleven below reach thirty-two, and
    // no further: a wide-ABI address above 4GB has nowhere to go and used to
    // be truncated in silence, leaving a program that quietly read the wrong
    // place.  The absolute selectors name an address, the rest an offset that
    // may be negative.
    if (rel.type == R_PARISC_DIR21L || rel.type == R_PARISC_PLABEL21L)
      checkUInt(ctx, loc, val, 32, rel);
    else
      checkInt(ctx, loc, static_cast<int64_t>(val), 32, rel);
    // The pair splits at bit 11: the L selector takes what is above it and
    // the R selector the eleven bits below, so that 2048 * L + R is the value
    // again.
    uint32_t high = static_cast<uint32_t>(
                        (static_cast<int64_t>(val) + roundAddend(rel)) >> 11) &
                    0x1fffff;
    uint32_t insn = (read32be(loc) & ~0x001fffff) | PARISC::assemble21(high);
    // The DLT is named relative to %r19, the linkage table pointer a call
    // through an import stub leaves behind.  An executable has no such
    // pointer -- it reaches the same table through %dp -- so point the addil
    // of the pair there instead, as GNU ld does.
    if (!ctx.arg.isPic && isDltRel(rel.type) && (insn >> 26) == 0x0a)
      insn = (insn & ~(0x1fu << 21)) | (27u << 21);
    write32be(loc, insn);
    break;
  }
  case R_PARISC_DIR14R:
  case R_PARISC_DPREL14R:
  case R_PARISC_DLTIND14R:
  case R_PARISC_PLABEL14R:
  case R_PARISC_TPREL14R:
  case R_PARISC_LTOFF_TP14R:
  case R_PARISC_TLS_GD14R:
  case R_PARISC_TLS_LDM14R:
  case R_PARISC_TLS_LDO14R:
    // A DLT load relaxed to the symbol's own distance from $global$: the ldw
    // from the slot becomes an ldo, whose fields are ldw's with the space
    // selector clear, which canRelaxDlt checked.
    if (rel.type == R_PARISC_DLTIND14R && rel.expr == RE_PARISC_DPREL)
      write32be(loc, (read32be(loc) & 0x03ffffff) | (0x0du << 26));
    // The eleven bits below the split.
    write14(loc, rel, lowPart(rel, val));
    break;
  case R_PARISC_DIR14F:
  case R_PARISC_DLTIND14F:
  case R_PARISC_DPREL14F:
  case R_PARISC_LTOFF_TP14F:
    write14(loc, rel, static_cast<int64_t>(val), /*whole=*/true);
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
                       PARISC::assemble17(lowPart(rel, val) >> 2));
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
  // A call that goes through the PLT lands on a descriptor rather than on
  // code, so it always needs the stub that reads the pair and switches the
  // data pointer -- range has nothing to do with it.
  if (s.isInPlt(ctx))
    return true;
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
  // A PLT entry is a function descriptor, not code: the target address and the
  // data pointer to run it with.  When the entry carries an IPLT relocation --
  // against the symbol when it is preemptible, otherwise a relative one whose
  // addend is the function's address -- the dynamic linker fills it in and
  // nothing needs writing here.
  //
  // A wide-ABI descriptor for a symbol nothing can preempt in a link with no
  // dynamic linker to do the filling is written now instead.  Its address sits
  // at 0x10 and its data pointer at 0x18.
  if (!ctx.arg.is64 || sym.isPreemptible || ctx.arg.isPic)
    return;
  write64be(buf + 16, sym.getVA(ctx));
  write64be(buf + 24,
            ctx.sym.pariscGlobal ? ctx.sym.pariscGlobal->getVA(ctx) : 0);
}

void elf::setPARISCTargetInfo(Ctx &ctx) { ctx.target.reset(new Parisc(ctx)); }
