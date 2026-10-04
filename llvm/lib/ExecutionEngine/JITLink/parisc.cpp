//===--- parisc.cpp - Generic JITLink PA-RISC edge kinds, utilities -------===//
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

#include "llvm/ExecutionEngine/JITLink/parisc.h"

#define DEBUG_TYPE "jitlink"

namespace llvm::jitlink::parisc {

const char NullPointerContent[PointerSize] = {0x00, 0x00, 0x00, 0x00};

// ldil L%target, %r1
// ldo  R%target(%r1), %r1
// bv   %r0(%r1)
// nop
//
// The two immediate fields are filled in by Dir21L and Dir14R edges.  Verified
// against hppa2.0-unknown-linux-gnu-as.
const uint8_t StubContent[StubEntrySize] = {
    0x20, 0x20, 0x00, 0x00, // ldil L%0, %r1
    0x34, 0x21, 0x00, 0x00, // ldo  R%0(%r1), %r1
    0xe8, 0x20, 0xc0, 0x00, // bv   %r0(%r1)
    0x08, 0x00, 0x02, 0x40, // nop
};

const char *getEdgeKindName(Edge::Kind K) {
  switch (K) {
  case Pointer32:
    return "Pointer32";
  case Pointer64:
    return "Pointer64";
  case Delta32:
    return "Delta32";
  case Dir21L:
    return "Dir21L";
  case Dir14R:
    return "Dir14R";
  case Branch12PCRel:
    return "Branch12PCRel";
  case Branch17PCRel:
    return "Branch17PCRel";
  case Branch22PCRel:
    return "Branch22PCRel";
  case GOTOffset21L:
    return "GOTOffset21L";
  case GOTOffset14R:
    return "GOTOffset14R";
  case RequestGOTAndTransformToGOTOffset21L:
    return "RequestGOTAndTransformToGOTOffset21L";
  case RequestGOTAndTransformToGOTOffset14R:
    return "RequestGOTAndTransformToGOTOffset14R";
  default:
    return getGenericEdgeKindName(K);
  }
}

} // namespace llvm::jitlink::parisc
