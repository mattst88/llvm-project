# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld --no-relax %t.o -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s
# RUN: llvm-readelf -S -s -x .got %t | FileCheck --check-prefix=DLT %s

## PA-RISC's GOT is the DLT, addressed from %dp rather than from its own base.
## %dp holds $global$, which the linker defines; a DLTIND relocation therefore
## resolves to the slot's distance from that symbol, not from the start of
## .got.

  .text
  .globl _start
  .type _start,@function
_start:
  addil LT'var, %r27
  ldw RT'var(%r1), %r28
  bv,n %r0(%r2)
  .size _start, .-_start

  .data
  .globl var
var:
  .word 0x12345678

## The DLT here holds one slot, and $global$ sits at the start of .got, so the
## slot is at offset zero from %dp.
# CHECK-LABEL: <_start>:
# CHECK-NEXT:    addil 0, %r27
# CHECK-NEXT:    ldw 0(%r1), %r28

## $global$ is defined at the start of .got, and the slot holds var's address.
# DLT:      .got PROGBITS [[GOT:[0-9a-f]+]]
# DLT:      [[GOT]] {{.*}} $global$
# DLT:      [[#%.8x,VAR:]] {{.*}} var
# DLT:      Hex dump of section '.got':
# DLT-NEXT: 0x[[GOT]] [[#%.8x,VAR]]
