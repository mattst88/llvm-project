//===--- ELF_parisc.cpp - JIT link implementation for ELF/parisc ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// ELF/parisc jit-link implementation.
//
//===----------------------------------------------------------------------===//

#include "llvm/ExecutionEngine/JITLink/ELF_parisc.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/ExecutionEngine/JITLink/JITLink.h"
#include "llvm/ExecutionEngine/JITLink/parisc.h"
#include "llvm/Object/ELF.h"
#include "llvm/Object/ELFObjectFile.h"
#include "llvm/Support/Debug.h"
#include "llvm/Support/FormatVariadic.h"

#include "DefineExternalSectionStartAndEndSymbols.h"
#include "ELFLinkGraphBuilder.h"
#include "JITLinkGeneric.h"

#define DEBUG_TYPE "jitlink"

using namespace llvm;
using namespace llvm::jitlink;

namespace {

constexpr StringRef ELFGOTSymbolName = "_GLOBAL_OFFSET_TABLE_";

Error buildTables_ELF_parisc(LinkGraph &G) {
  LLVM_DEBUG(dbgs() << "Visiting edges in graph:\n");

  parisc::GOTTableManager GOT;
  parisc::StubTableManager Stubs;
  visitExistingEdges(G, GOT, Stubs);
  return Error::success();
}

} // namespace

namespace llvm::jitlink {

class ELFJITLinker_parisc : public JITLinker<ELFJITLinker_parisc> {
  friend class JITLinker<ELFJITLinker_parisc>;

public:
  ELFJITLinker_parisc(std::unique_ptr<JITLinkContext> Ctx,
                      std::unique_ptr<LinkGraph> G,
                      PassConfiguration PassConfig)
      : JITLinker(std::move(Ctx), std::move(G), std::move(PassConfig)) {
    getPassConfig().PostAllocationPasses.push_back(
        [this](LinkGraph &G) { return getOrCreateGOTSymbol(G); });
  }

private:
  Symbol *GOTSymbol = nullptr;

  Error applyFixup(LinkGraph &G, Block &B, const Edge &E) const {
    return parisc::applyFixup(G, B, E, GOTSymbol);
  }

  // Every data-pointer-relative fixup measures from one place, so the graph
  // needs a symbol for the GOT even when nothing in the object named it.
  Error getOrCreateGOTSymbol(LinkGraph &G) {
    auto DefineExternalGOTSymbolIfPresent =
        createDefineExternalSectionStartAndEndSymbolsPass(
            [&](LinkGraph &LG, Symbol &Sym) -> SectionRangeSymbolDesc {
              if (Sym.getName() != nullptr &&
                  *Sym.getName() == ELFGOTSymbolName)
                if (auto *GOTSection = G.findSectionByName(
                        parisc::GOTTableManager::getSectionName())) {
                  GOTSymbol = &Sym;
                  return {*GOTSection, true};
                }
              return {};
            });

    if (auto Err = DefineExternalGOTSymbolIfPresent(G))
      return Err;

    if (GOTSymbol)
      return Error::success();

    // The object did not reference the GOT symbol, so define it ourselves if a
    // GOT section exists.
    if (auto *GOTSection =
            G.findSectionByName(parisc::GOTTableManager::getSectionName())) {
      SectionRange GOTSectionRange(*GOTSection);
      GOTSymbol =
          &G.addAbsoluteSymbol(ELFGOTSymbolName, GOTSectionRange.getStart(), 0,
                               Linkage::Strong, Scope::Local, true);
    }

    return Error::success();
  }
};

// One builder serves both widths: the wide ABI shares its relocation numbers
// with the narrow one and differs in how wide the data ones are.
template <typename ELFT>
class ELFLinkGraphBuilder_parisc : public ELFLinkGraphBuilder<ELFT> {
private:
  using Base = ELFLinkGraphBuilder<ELFT>;
  using Base::G;

  Error addRelocations() override {
    LLVM_DEBUG(dbgs() << "Processing relocations:\n");

    using Self = ELFLinkGraphBuilder_parisc<ELFT>;
    for (const auto &RelSect : Base::Sections) {
      if (RelSect.sh_type == ELF::SHT_REL)
        return make_error<StringError>("No SHT_REL in valid " +
                                           G->getTargetTriple().getArchName() +
                                           " ELF object files",
                                       inconvertibleErrorCode());

      if (Error Err = Base::forEachRelaRelocation(RelSect, this,
                                                  &Self::addSingleRelocation))
        return Err;
    }

    return Error::success();
  }

  Error addSingleRelocation(const typename ELFT::Rela &Rel,
                            const typename ELFT::Shdr &FixupSect,
                            Block &BlockToFix) {
    uint32_t ELFReloc = Rel.getType(false);

    if (ELFReloc == ELF::R_PARISC_NONE)
      return Error::success();

    uint32_t SymbolIndex = Rel.getSymbol(false);
    auto ObjSymbol = Base::Obj.getRelocationSymbol(Rel, Base::SymTabSec);
    if (!ObjSymbol)
      return ObjSymbol.takeError();

    Symbol *GraphSymbol = Base::getGraphSymbol(SymbolIndex);
    if (!GraphSymbol)
      return make_error<StringError>(
          formatv("Could not find symbol at given index, did you add it to "
                  "JITSymbolTable? index: {0}, shndx: {1} Size of table: {2}",
                  SymbolIndex, (*ObjSymbol)->st_shndx,
                  Base::GraphSymbols.size()),
          inconvertibleErrorCode());

    int64_t Addend = Rel.r_addend;
    Edge::Kind Kind = Edge::Invalid;

    switch (ELFReloc) {
    case ELF::R_PARISC_DIR32:
      Kind = parisc::Pointer32;
      break;
    case ELF::R_PARISC_DIR64:
      Kind = parisc::Pointer64;
      break;
    // A function pointer in the wide ABI names a descriptor rather than the
    // function.  Nothing here builds one yet, so say so instead of quietly
    // planting the entry point where a descriptor is expected.
    case ELF::R_PARISC_FPTR64:
      return make_error<JITLinkError>(
          "In " + Base::G->getName() +
          ": R_PARISC_FPTR64 needs a function descriptor, which this "
          "backend does not build yet");
    case ELF::R_PARISC_DIR21L:
      Kind = parisc::Dir21L;
      break;
    case ELF::R_PARISC_DIR14R:
      Kind = parisc::Dir14R;
      break;
    case ELF::R_PARISC_PCREL32:
      Kind = parisc::Delta32;
      break;
    case ELF::R_PARISC_PCREL22F:
      Kind = parisc::Branch22PCRel;
      break;
    case ELF::R_PARISC_PCREL17F:
      Kind = parisc::Branch17PCRel;
      break;
    case ELF::R_PARISC_PCREL12F:
      Kind = parisc::Branch12PCRel;
      break;
    // DLTIND21L/DLTIND14R are the LTOFF relocations: a reference to the
    // target's GOT entry, measured from the data pointer.
    case ELF::R_PARISC_DLTIND21L:
      Kind = parisc::RequestGOTAndTransformToGOTOffset21L;
      break;
    case ELF::R_PARISC_DLTIND14R:
      Kind = parisc::RequestGOTAndTransformToGOTOffset14R;
      break;
    default:
      return make_error<JITLinkError>(
          "In " + G->getName() + ": Unsupported parisc relocation type " +
          object::getELFRelocationTypeName(ELF::EM_PARISC, ELFReloc));
    }

    auto FixupAddress = orc::ExecutorAddr(FixupSect.sh_addr) + Rel.r_offset;
    Edge::OffsetT Offset = FixupAddress - BlockToFix.getAddress();
    Edge GE(Kind, Offset, *GraphSymbol, Addend);
    LLVM_DEBUG({
      dbgs() << "    ";
      printEdge(dbgs(), BlockToFix, GE, parisc::getEdgeKindName(Kind));
      dbgs() << "\n";
    });

    BlockToFix.addEdge(std::move(GE));
    return Error::success();
  }

public:
  ELFLinkGraphBuilder_parisc(StringRef FileName,
                             const object::ELFFile<ELFT> &Obj,
                             std::shared_ptr<orc::SymbolStringPool> SSP,
                             Triple TT, SubtargetFeatures Features)
      : ELFLinkGraphBuilder<ELFT>(Obj, std::move(SSP), std::move(TT),
                                  std::move(Features), FileName,
                                  parisc::getEdgeKindName) {}
};

Expected<std::unique_ptr<LinkGraph>> createLinkGraphFromELFObject_parisc(
    MemoryBufferRef ObjectBuffer, std::shared_ptr<orc::SymbolStringPool> SSP) {
  LLVM_DEBUG({
    dbgs() << "Building jitlink graph for new input "
           << ObjectBuffer.getBufferIdentifier() << "...\n";
  });

  auto ELFObj = object::ObjectFile::createELFObjectFile(ObjectBuffer);
  if (!ELFObj)
    return ELFObj.takeError();

  auto Features = (*ELFObj)->getFeatures();
  if (!Features)
    return Features.takeError();

  assert(((*ELFObj)->getArch() == Triple::hppa ||
          (*ELFObj)->getArch() == Triple::hppa64) &&
         "Only PA-RISC is supported");

  if ((*ELFObj)->getBytesInAddress() == 8) {
    auto &ELFObjFile = cast<object::ELFObjectFile<object::ELF64BE>>(**ELFObj);
    return ELFLinkGraphBuilder_parisc<object::ELF64BE>(
               (*ELFObj)->getFileName(), ELFObjFile.getELFFile(),
               std::move(SSP), (*ELFObj)->makeTriple(), std::move(*Features))
        .buildGraph();
  }

  auto &ELFObjFile = cast<object::ELFObjectFile<object::ELF32BE>>(**ELFObj);
  return ELFLinkGraphBuilder_parisc<object::ELF32BE>(
             (*ELFObj)->getFileName(), ELFObjFile.getELFFile(), std::move(SSP),
             (*ELFObj)->makeTriple(), std::move(*Features))
      .buildGraph();
}

void link_ELF_parisc(std::unique_ptr<LinkGraph> G,
                     std::unique_ptr<JITLinkContext> Ctx) {
  PassConfiguration Config;
  const Triple &TT = G->getTargetTriple();
  if (Ctx->shouldAddDefaultTargetPasses(TT)) {
    // Add a mark-live pass.
    if (auto MarkLive = Ctx->getMarkLivePass(TT))
      Config.PrePrunePasses.push_back(std::move(MarkLive));
    else
      Config.PrePrunePasses.push_back(markAllSymbolsLive);

    // Add an in-place GOT/stubs build pass.
    Config.PostPrunePasses.push_back(buildTables_ELF_parisc);

    // Resolve any external section start / end symbols.
    Config.PostAllocationPasses.push_back(
        createDefineExternalSectionStartAndEndSymbolsPass(
            identifyELFSectionStartAndEndSymbols));
  }

  if (auto Err = Ctx->modifyPassConfig(*G, Config))
    return Ctx->notifyFailed(std::move(Err));

  ELFJITLinker_parisc::link(std::move(Ctx), std::move(G), std::move(Config));
}

} // namespace llvm::jitlink
