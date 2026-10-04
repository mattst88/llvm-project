# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld -pie %t.o -o %t
# RUN: llvm-readelf -S -s %t | FileCheck --check-prefix=SEC %s
# RUN: llvm-objdump -s -j .PARISC.unwind %t | FileCheck %s

## glibc's crtn.o declares .PARISC.unwind with no flags and puts in it the
## entries closing _init and _fini.  GNU ld merges them into the loaded table
## with everyone else's and relocates them; so must we, or each segment-relative
## word is a "non-ABS relocation" in a non-allocated section.

# SEC: .PARISC.unwind PROGBITS {{.*}} 000010 00 A 0 0 4
# SEC: 00010160 {{.*}} _start

## _start and its end, from the PIE's base of zero.
# CHECK:      Contents of section .PARISC.unwind:
# CHECK-NEXT: 00010160 00010164 08000000 00000000

  .text
  .globl _start
_start:
  nop
  bv,n %r0(%r2)

  .section .PARISC.unwind,""
  .p2align 2
  .reloc ., R_PARISC_SEGREL32, _start
  .word 0
  .reloc ., R_PARISC_SEGREL32, _start+4
  .word 0
  .word 0x08000000
  .word 0
