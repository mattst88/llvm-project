# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld %t.o --defsym=x=0x127f8 -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

## The halves of a pair that names a symbol directly are GNU's LR and RR
## selectors: the addend is rounded to the nearest multiple of 8192 before the
## high part is taken and the low part carries what the rounding left out.  A
## compiler relies on that to load the high part of a structure's address once
## and give each field access an R half with an addend of its own; gcc does so
## all over glibc, whose malloc faulted on its first access to mp_ in a static
## executable when the two halves were instead cut from S + A as a whole.
##
## x is 0x127f8, eight bytes short of a multiple of 2048, so that any addend
## from 8 up carries into the high part if the sum is split as a whole.

# CHECK-LABEL: <_start>:
## L%x = 0x12000 >> 11.  R%x+0x44 stays 0x7f8 + 0x44 and R%x+0xffc
## 0x7f8 + 0xffc; neither is reduced below 2048.
# CHECK-NEXT:    ldil 36, %r1
# CHECK-NEXT:    ldw 2108(%r1), %r3
# CHECK-NEXT:    ldw 6132(%r1), %r3
## An addend of 0x1000 and up rounds to 0x2000: the high part is 0x14000 >> 11
## and the low part 0x7f8 less what the rounding added.
# CHECK-NEXT:    ldil 40, %r1
# CHECK-NEXT:    ldw -2056(%r1), %r3
# CHECK-NEXT:    ldw -2052(%r1), %r3
# CHECK-NEXT:    ldw 6132(%r1), %r3
## be takes its R half the same way: (0x7f8 + 0x44) / 4 words.
# CHECK-NEXT:    be 2108(%sr4,%r1)
# CHECK-NEXT:    nop

  .text
  .globl _start
  .type _start,@function
_start:
  ldil L%x, %r1
  ldw R%x+0x44(%r1), %r3
  ldw R%x+0xffc(%r1), %r3
  ldil L%x+0x1000, %r1
  ldw R%x+0x1000(%r1), %r3
  ldw R%x+0x1004(%r1), %r3
  ldw R%x+0x2ffc(%r1), %r3
  be R%x+0x44(%sr4,%r1)
  nop
