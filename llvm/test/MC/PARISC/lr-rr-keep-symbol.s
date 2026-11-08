# RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o %t.o
# RUN: llvm-readelf -r %t.o | FileCheck %s

## The linker rounds the addend of each half of an L'/R' pair on its own, so
## both halves must name the same symbol.  A local symbol in a mergeable
## section keeps its name when the addend is nonzero, so the halves that have
## no addend must keep it too, or the pair splits between the symbol and its
## section and the address is off by up to 4096.

  .text
  ldil L%.Lc, %r20
  ldw R%.Lc+12(%r20), %r21
  ldw R%.Lc(%r20), %r22
  ldil L%.Ld, %r20
  ldo R%.Ld(%r20), %r23
  addil LR'.Ld-$global$, %r27
  ldo RR'.Ld-$global$(%r1), %r24
  be R%.Le(%sr4, %r20)
  nop

  .section .rodata.cst16,"aM",@progbits,16
  .space 32
.Lc:
  .word 1, 2, 3, 4

  .section .rodata,"a"
  .space 16
.Ld:
  .word 5

  .section .text.e,"ax"
.Le:
  nop

# CHECK:      R_PARISC_DIR21L {{.*}} .Lc + 0
# CHECK-NEXT: R_PARISC_DIR14R {{.*}} .Lc + c
# CHECK-NEXT: R_PARISC_DIR14R {{.*}} .Lc + 0
# CHECK-NEXT: R_PARISC_DIR21L {{.*}} .Ld + 0
# CHECK-NEXT: R_PARISC_DIR14R {{.*}} .Ld + 0
# CHECK-NEXT: R_PARISC_DPREL21L {{.*}} .Ld + 0
# CHECK-NEXT: R_PARISC_DPREL14R {{.*}} .Ld + 0
# CHECK-NEXT: R_PARISC_DIR17R {{.*}} .Le + 0
