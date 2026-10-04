# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld %t.o -o %t
# RUN: llvm-readelf -h -x .data %t | FileCheck %s

## The wide ABI shares its relocation numbers with the narrow one and differs
## in the width of the data ones.  Reading a 64-bit object at all takes the
## right ELF class throughout the backend: the relocation scan and the header
## flags were both written for 32-bit input only.

  .text
  .globl _start
  .type _start,@function
_start:
  bv,n %r0(%r2)
  .size _start, .-_start

  .data
  .globl ptr
ptr:
  .quad _start

## The wide bit and PA2.0 belong in the header's flags, beside the trap-null
## bit GNU ld has set since 1993.
# CHECK: Class: ELF64
# CHECK: Machine: HPPA
# CHECK: Flags: 0x90214

## And the pointer holds a full 64-bit address.
# CHECK:      Hex dump of section '.data':
# CHECK-NEXT: 00000000 00
