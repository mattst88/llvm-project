//===-- PARISCSelectionDAGInfo.cpp - PA-RISC SelectionDAG Info ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// On the PA-8x00 a sub-word store waits for a store still going to its word,
// which it has to merge with: four cycles behind one to the same word and one
// behind one to the same doubleword, less as stores come between.  Sixteen
// bytes stored in address order take 73 cycles.  Stored so that each next one
// falls in another doubleword they take 19, so the order of these stores is
// worth fixing, and it can only be fixed here: past this point a copy's loads
// and stores may alias, and only the chain says what can move.
//
//===----------------------------------------------------------------------===//

#include "PARISCSelectionDAGInfo.h"
#include "PARISCISelLowering.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/CodeGen/TargetLowering.h"
#include "llvm/Support/MathExtras.h"

using namespace llvm;

namespace {
struct Piece {
  uint64_t Offset;
  MVT VT;
};
} // namespace

/// The pieces a copy of Size bytes is made of, in the order to store them.
/// False if it is left to a call.
static bool getPieces(SelectionDAG &DAG, SDValue Size, Align DstAlign,
                      Align SrcAlign, bool IsVolatile, unsigned Limit,
                      bool AlwaysInline, SmallVectorImpl<Piece> &Pieces) {
  auto *C = dyn_cast<ConstantSDNode>(Size);
  if (!C || DstAlign >= Align(4) || C->getZExtValue() < 4)
    return false;

  uint64_t Bytes = C->getZExtValue();
  uint64_t Step = std::min(DstAlign, SrcAlign).value();
  if (Bytes / Step + Bytes % Step > Limit && !AlwaysInline)
    return false;

  for (uint64_t Off = 0; Off < Bytes; Off += Step)
    Pieces.push_back({Off, Step == 2 && Off + 2 <= Bytes ? MVT::i16 : MVT::i8});

  // A volatile copy has an order of its own.  Otherwise take the first bytes
  // of the words, then the next, and through each round go from word to word
  // by the reversed bits of their numbers: 0, 8, 4, 12, 1, 9, 5, 13...
  if (!IsVolatile)
    llvm::stable_sort(Pieces, [](const Piece &A, const Piece &B) {
      auto Key = [](const Piece &P) {
        return std::make_pair(P.Offset & 3,
                              reverseBits(uint32_t(P.Offset >> 2)));
      };
      return Key(A) < Key(B);
    });
  return true;
}

static SDValue loadPiece(SelectionDAG &DAG, const SDLoc &DL, SDValue Chain,
                         SDValue Src, const Piece &P, Align SrcAlign,
                         bool IsVolatile, MachinePointerInfo PtrInfo) {
  EVT RegVT =
      DAG.getTargetLoweringInfo().getTypeToTransformTo(*DAG.getContext(), P.VT);
  return DAG.getExtLoad(
      ISD::EXTLOAD, DL, RegVT, Chain,
      DAG.getMemBasePlusOffset(Src, TypeSize::getFixed(P.Offset), DL),
      PtrInfo.getWithOffset(P.Offset), P.VT,
      commonAlignment(SrcAlign, P.Offset),
      IsVolatile ? MachineMemOperand::MOVolatile : MachineMemOperand::MONone);
}

static SDValue storePiece(SelectionDAG &DAG, const SDLoc &DL, SDValue Chain,
                          SDValue Value, SDValue Dst, const Piece &P,
                          Align DstAlign, bool IsVolatile,
                          MachinePointerInfo PtrInfo) {
  return DAG.getTruncStore(
      Chain, DL, Value,
      DAG.getMemBasePlusOffset(Dst, TypeSize::getFixed(P.Offset), DL),
      PtrInfo.getWithOffset(P.Offset), P.VT,
      commonAlignment(DstAlign, P.Offset),
      IsVolatile ? MachineMemOperand::MOVolatile : MachineMemOperand::MONone);
}

SDValue PARISCSelectionDAGInfo::EmitTargetCodeForMemcpy(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Chain, SDValue Dst, SDValue Src,
    SDValue Size, Align DstAlign, Align SrcAlign, bool IsVolatile,
    bool AlwaysInline, MachinePointerInfo DstPtrInfo,
    MachinePointerInfo SrcPtrInfo) const {
  SmallVector<Piece, 32> Pieces;
  unsigned Limit =
      DAG.getTargetLoweringInfo().getMaxStoresPerMemcpy(DAG.shouldOptForSize());
  if (!getPieces(DAG, Size, DstAlign, SrcAlign, IsVolatile, Limit, AlwaysInline,
                 Pieces))
    return SDValue();

  // Each load right before its store, which takes one register at a time.
  for (const Piece &P : Pieces) {
    SDValue Load =
        loadPiece(DAG, DL, Chain, Src, P, SrcAlign, IsVolatile, SrcPtrInfo);
    Chain = storePiece(DAG, DL, Load.getValue(1), Load, Dst, P, DstAlign,
                       IsVolatile, DstPtrInfo);
  }
  return Chain;
}

SDValue PARISCSelectionDAGInfo::EmitTargetCodeForMemmove(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Chain, SDValue Dst, SDValue Src,
    SDValue Size, Align DstAlign, Align SrcAlign, bool IsVolatile,
    MachinePointerInfo DstPtrInfo, MachinePointerInfo SrcPtrInfo) const {
  SmallVector<Piece, 32> Pieces;
  unsigned Limit = DAG.getTargetLoweringInfo().getMaxStoresPerMemmove(
      DAG.shouldOptForSize());
  if (!getPieces(DAG, Size, DstAlign, SrcAlign, IsVolatile, Limit,
                 /*AlwaysInline=*/false, Pieces))
    return SDValue();

  // The two may overlap: every load goes first.
  SmallVector<SDValue, 32> Loads, Chains;
  for (const Piece &P : Pieces) {
    Loads.push_back(
        loadPiece(DAG, DL, Chain, Src, P, SrcAlign, IsVolatile, SrcPtrInfo));
    Chains.push_back(Loads.back().getValue(1));
  }
  Chain = DAG.getNode(ISD::TokenFactor, DL, MVT::Other, Chains);
  for (auto [P, Load] : zip(Pieces, Loads))
    Chain = storePiece(DAG, DL, Chain, Load, Dst, P, DstAlign, IsVolatile,
                       DstPtrInfo);
  return Chain;
}

bool PARISCSelectionDAGInfo::isTargetMemoryOpcode(unsigned Opcode) const {
  return Opcode == PARISCISD::STORE_UNALIGNED;
}
