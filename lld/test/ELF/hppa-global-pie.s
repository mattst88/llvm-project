# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld --no-relax -pie %t.o -o %t
# RUN: llvm-readelf -S -s %t | FileCheck --check-prefix=SYM %s
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

## A PIE's Scrt1.o finds its data pointer PC-relatively, with PCREL21L and
## PCREL14R against $global$.  The linker defines $global$, so it must not be
## an absolute symbol, which those relocations cannot reach from
## position-independent code; it ends up at the DLT like any other link's.

# SYM: .got PROGBITS 000201fc
# SYM: 000201fc 0 NOTYPE LOCAL HIDDEN {{.*}} $global$

## As in Scrt1.o: %r27 = 0x10184 | 3, the return point with the privilege
## bits, and the PC-relative fields count from P + 8, so each addend carries
## the 3 and the distance from P + 8 to the return point.
## 0x10187 + 0x10000 + 0x75 = 0x201fc.
# CHECK:      1017c: bl 0x10184, %r27
# CHECK-NEXT: 10180: addil 32, %r27
# CHECK-NEXT: 10184: ldo 117(%r1), %r27

  .text
  .globl _start
  .type _start,@function
_start:
  bl 1f, %r27
  .reloc ., R_PARISC_PCREL21L, $global$+1
  addil 0, %r27
1:
  .reloc ., R_PARISC_PCREL14R, $global$+5
  ldo 0(%r1), %r27
  addil LT'var, %r27
  ldw RT'var(%r1), %r28
  bv,n %r0(%r2)
  .size _start, .-_start

  .data
  .globl var
var:
  .word 0
