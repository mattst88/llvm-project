# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld --defsym=abs=0x1234 %t.o -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck --check-prefixes=CHECK,EXE %s
# RUN: llvm-readelf -s %t | FileCheck --check-prefix=SYM %s
# RUN: ld.lld --defsym=abs=0x1234 -pie %t.o -o %t.pie
# RUN: llvm-objdump -d --no-show-raw-insn %t.pie | FileCheck --check-prefixes=CHECK,PIC %s
# RUN: ld.lld --defsym=abs=0x1234 -shared %t.o -o %t.so
# RUN: llvm-objdump -d --no-show-raw-insn %t.so | FileCheck --check-prefix=SO %s
# RUN: ld.lld --defsym=abs=0x1234 --no-relax %t.o -o %t.norelax
# RUN: llvm-objdump -d --no-show-raw-insn %t.norelax | FileCheck --check-prefix=NORELAX %s

## A DLT slot holding the address of a symbol in the same module holds a link
## time constant's distance from $global$, so the linker turns the load of the
## slot into an ldo of that distance, the way GNU ld's DPREL conversion names
## the symbol directly.  %r19 holds $global$ wherever the DLT is reachable
## from it, so the relaxed pair is position-independent too.

  .text
  .globl _start
  .type _start,@function
_start:
  addil LT'local, %r19
  ldw RT'local(%r1), %r28
  addil LT'hidden, %r19
  ldw RT'hidden(%r1), %r20
## An absolute symbol does not move with the load bias the way %r19 does.
## (Defined on the command line: llvm-mc resolves LT' of one it can see.)
  addil LT'abs, %r19
  ldw RT'abs(%r1), %r21
## Something between the two halves might read the %r1 the addil wrote.
  addil LT'split, %r19
  nop
  ldw RT'split(%r1), %r22
## A second RT' half against shared reads the %r1 of an addil that is not
## beside it, so no load of shared is relaxed in this section, even the pair
## that is adjacent.
  addil LT'shared, %r19
  ldw RT'shared(%r1), %r23
  ldw RT'shared(%r1), %r24
## An LT' half with no RT' half beside it may branch to the RT' half of a pair
## that is adjacent, bringing the slot's high part with it.
  addil LT'joined, %r19
  b,n .Ljoin
  addil LT'joined, %r19
.Ljoin:
  ldw RT'joined(%r1), %r25
  bv,n %r0(%r2)
  .size _start, .-_start

  .data
  .globl local, hidden, shared, split, joined
  .hidden hidden, shared, split, joined
local:
  .word 1
hidden:
  .word 2
shared:
  .word 3
split:
  .word 4
joined:
  .word 5

## local is 0x10010 past $global$ and hidden 0x10014: 32 << 11
## plus 16 and 20.
# SYM: 00030158 {{.*}} $global$
# SYM: 00040168 {{.*}} local

# CHECK-LABEL: <_start>:
# EXE-NEXT:    addil 32, %r27
# PIC-NEXT:    addil 32, %r19
# CHECK-NEXT:  ldo 16(%r1), %r28
# EXE-NEXT:    addil 32, %r27
# PIC-NEXT:    addil 32, %r19
# CHECK-NEXT:  ldo 20(%r1), %r20
# CHECK-NEXT:  addil
# CHECK-NEXT:  ldw {{-?[0-9]+}}(%r1), %r21
# CHECK-NEXT:  addil
# CHECK-NEXT:  nop
# CHECK-NEXT:  ldw {{-?[0-9]+}}(%r1), %r22
# CHECK-NEXT:  addil
# CHECK-NEXT:  ldw {{-?[0-9]+}}(%r1), %r23
# CHECK-NEXT:  ldw {{-?[0-9]+}}(%r1), %r24
# CHECK-NEXT:  addil
# CHECK-NEXT:  b,n
# CHECK-NEXT:  addil
# CHECK-NEXT:  ldw {{-?[0-9]+}}(%r1), %r25

## local is preemptible in a shared object, so it keeps its slot there; the
## hidden symbol is relaxed.
# SO-LABEL: <_start>:
# SO-NEXT:     addil {{-?[0-9]+}}, %r19
# SO-NEXT:     ldw {{-?[0-9]+}}(%r1), %r28
# SO-NEXT:     addil {{-?[0-9]+}}, %r19
# SO-NEXT:     ldo {{-?[0-9]+}}(%r1), %r20

# NORELAX-LABEL: <_start>:
# NORELAX-NEXT: addil
# NORELAX-NEXT: ldw {{-?[0-9]+}}(%r1), %r28
# NORELAX-NEXT: addil
# NORELAX-NEXT: ldw {{-?[0-9]+}}(%r1), %r20
