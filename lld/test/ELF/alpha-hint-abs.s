# REQUIRES: alpha
# RUN: rm -rf %t && split-file %s %t
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/a.s -o %t/a.o
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/b.s -o %t/b.o
# RUN: ld.lld -pie %t/a.o %t/b.o -o %t/pie
# RUN: llvm-objdump -d --no-show-raw-insn %t/pie | FileCheck %s

## A branch hint cannot make a link fail. In a PIE the distance to an absolute
## symbol is unknown, so the hint keeps what the assembler wrote.

# CHECK: <_start>:
# CHECK-NEXT: jsr $26, ($27)

#--- a.s
.globl _start
_start:
  jsr $26, ($27), ext

#--- b.s
.globl ext
ext = 0x1000
