# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t1.o
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t2.o \
# RUN:   --defsym SECOND=1
# RUN: ld.lld %t1.o %t2.o -o %t
# RUN: llvm-readelf -s %t | FileCheck --check-prefix=SYM %s
# RUN: llvm-objdump -s -j .PARISC.unwind %t | FileCheck %s

## gcc puts each object's unwind entries in one .PARISC.unwind outside every
## comdat, so the entry for a comdat function the linker discards refers to a
## discarded section.  libstdc++.a's locale.o and c++locale.o both do this.
## GNU ld zeroes such an entry; an error here failed every -static-libstdc++
## link.

# SYM: 000200dc {{.*}} FUNC GLOBAL DEFAULT {{.*}} f

## The first object's entry for f, from the code segment's base; then the
## second's, zero.
# CHECK:      Contents of section .PARISC.unwind:
# CHECK-NEXT: 000100dc 000100e0 08000000 00000000
# CHECK-NEXT: 00000000 00000000 08000000 00000000

  .section .text.f,"axG",@progbits,f,comdat
  .globl f
  .type f,@function
f:
  bv %r0(%r2)
  nop

.ifdef SECOND
  .section .PARISC.unwind,"a"
  .p2align 2
  .reloc ., R_PARISC_SEGREL32, .text.f
  .word 0
  .reloc ., R_PARISC_SEGREL32, .text.f+4
  .word 0
  .word 0x08000000
  .word 0
.else
  .text
  .globl _start
  .type _start,@function
_start:
  bv %r0(%r2)
  nop

  .section .PARISC.unwind,"a"
  .p2align 2
  .reloc ., R_PARISC_SEGREL32, .text.f
  .word 0
  .reloc ., R_PARISC_SEGREL32, .text.f+4
  .word 0
  .word 0x08000000
  .word 0
.endif
