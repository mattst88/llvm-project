//===-- llvm/BinaryFormat/PARISC.h - PA-RISC immediate encoding --*- C++ -*-==//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// PA-RISC scatters the bits of an immediate or branch displacement across the
// instruction word rather than storing them contiguously.  The functions below
// perform that scrambling; they mirror binutils' re_assemble_* helpers and are
// shared by everything that has to encode a PA-RISC field: the assembler
// backend, and any linker or JIT that resolves the corresponding relocations.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_BINARYFORMAT_PARISC_H
#define LLVM_BINARYFORMAT_PARISC_H

#include <cstdint>

namespace llvm {
namespace PARISC {

/// Sign-unextended immediate encoding: the sign bit moves to bit 0 and the
/// remaining bits shift up by one.
inline uint32_t lowSignUnext(int32_t N, unsigned Len) {
  uint32_t Sign = ((uint32_t)N >> (Len - 1)) & 1;
  uint32_t Rest = (uint32_t)N & ((1u << (Len - 1)) - 1);
  return (Rest << 1) | Sign;
}

/// Scramble a 21-bit immediate for LDIL/ADDIL.
inline uint32_t assemble21(uint32_t X) {
  uint32_t R = (X & 0x100000) >> 20;
  R |= (X & 0x0ffe00) >> 8;
  R |= (X & 0x000180) << 7;
  R |= (X & 0x00007c) << 14;
  R |= (X & 0x000003) << 12;
  return R;
}

/// Scramble a 12-bit word-unit displacement, as used by COMB.
inline uint32_t assemble12(int32_t W) {
  uint32_t V = (uint32_t)W & 0xfff;
  return ((V & 0x3ff) << 3) | ((V >> 10 & 1) << 2) | ((V >> 11) & 1);
}

/// Scramble a 17-bit word-unit displacement, as used by BL/B.
inline uint32_t assemble17(int32_t W) {
  uint32_t V = (uint32_t)W & 0x1ffff;
  return ((V & 0x10000) >> 16)   // w  -> bit 0
         | ((V & 0x0f800) << 5)  // w1 -> bits 20:16
         | ((V & 0x00400) >> 8)  // w2 -> bit 2
         | ((V & 0x003ff) << 3); // w  -> bits 12:3
}

/// Scramble a 22-bit word-unit displacement, as used by B,L.
inline uint32_t assemble22(int32_t W) {
  uint32_t V = (uint32_t)W & 0x3fffff;
  return ((V & 0x200000) >> 21)   // w  -> bit 0
         | ((V & 0x1f0000) << 5)  // w3 -> bits 25:21
         | ((V & 0x00f800) << 5)  // w1 -> bits 20:16
         | ((V & 0x000400) >> 8)  // w2 -> bit 2
         | ((V & 0x0003ff) << 3); // w  -> bits 12:3
}

/// Recover the signed word displacement assemble12 scattered into an
/// instruction.
inline int32_t disassemble12(uint32_t I) {
  uint32_t V = ((I >> 3) & 0x3ff) | ((I >> 2 & 1) << 10) | ((I & 1) << 11);
  return (int32_t)(V << 20) >> 20;
}

/// Recover the signed word displacement assemble17 scattered into an
/// instruction.
inline int32_t disassemble17(uint32_t I) {
  uint32_t V = ((I >> 3) & 0x3ff) | ((I >> 2 & 1) << 10) |
               ((I >> 16 & 0x1f) << 11) | ((I & 1) << 16);
  return (int32_t)(V << 15) >> 15;
}

/// Recover the signed word displacement assemble22 scattered into an
/// instruction.
inline int32_t disassemble22(uint32_t I) {
  uint32_t V = ((I >> 3) & 0x3ff) | ((I >> 2 & 1) << 10) |
               ((I >> 16 & 0x1f) << 11) | ((I >> 21 & 0x1f) << 16) |
               ((I & 1) << 21);
  return (int32_t)(V << 10) >> 10;
}

} // end namespace PARISC
} // end namespace llvm

#endif // LLVM_BINARYFORMAT_PARISC_H
