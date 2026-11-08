# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %S/Inputs/hppa-import-stub.s -o %t.lib.o
# RUN: ld.lld -shared -soname=lib.so %t.lib.o -o %t.so
# RUN: ld.lld --no-relax %t.o %t.so -o %t
# RUN: llvm-objdump -d %t | FileCheck %s
# RUN: llvm-readelf -r %t | FileCheck --check-prefix=REL %s
# RUN: llvm-readelf --dyn-syms %t | FileCheck --check-prefix=SYM %s

## A call into another module cannot be a plain branch: the callee runs with
## its own data pointer, and only its descriptor knows what that is.  The
## linker puts a stub at the call site to load the pair, jump, and leave the
## new pointer in %r19.

  .text
  .globl _start
  .type _start,@function
_start:
  bl callee, %r2
  nop
## A DLT reference as well, to show the other half: the table is named from
## %r19 inside a shared object, but an executable reaches it through %dp, so
## the addil is pointed there instead.
  addil LT'var, %r19
  ldw RT'var(%r1), %r28
  bv,n %r0(%r2)
  .size _start, .-_start

  .data
  .globl var
var:
  .word 0x2a
## Pad the data so the descriptor sits 0x10de0 past $global$: its low 11 bits
## have 0x400 set and bits 11-13 are nonzero, both of which an L%/R% split
## that disagrees with itself gets wrong.
  .space 0xdd8

## The call goes to the stub rather than to the descriptor, which is data.
# CHECK-LABEL: <_start>:
# CHECK-NEXT:    bl
# CHECK-NEXT:    nop
## The DLT access keeps its slot and changes only its base register, from the
## %r19 the input names to the %dp an executable has.
# CHECK-NEXT:    2b 60 {{.*}}addil{{.*}}%r27
# CHECK-NEXT:    ldw {{.*}}%r28
##
## The stub takes the descriptor's address from the data pointer into %r22,
## loads the entry point out of it into %r21, and jumps -- leaving the load of
## the callee's own data pointer in the branch's delay slot.
# CHECK-LABEL: <__parisc_import_stub_callee>:
## 33 << 11 plus 1504 is 0x10de0.
# CHECK-NEXT:    2b 68 10 00 addil 33, %r27
# CHECK-NEXT:    34 36 0b c0 ldo 1504(%r1), %r22
# CHECK-NEXT:    0e c0 10 95
# CHECK-NEXT:    ea a0 c0 00 {{.*}}bv{{.*}}%r21
# CHECK-NEXT:    0e c8 10 93

## The descriptor itself is filled in by the dynamic linker.
# REL: R_PARISC_IPLT {{.*}} callee

## The callee stays undefined with a zero value.  A function's address is its
## descriptor, so a nonzero value -- an x86-style canonical PLT entry -- would
## have the dynamic linker bind every other module's references to callee to
## this executable's descriptor slot, which is data.
# SYM: 00000000 0 FUNC GLOBAL DEFAULT UND callee
