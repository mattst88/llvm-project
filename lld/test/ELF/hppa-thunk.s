# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld %t.o -o %t
# RUN: llvm-objdump -d %t | FileCheck %s

# A PCREL17F call reaches +/-256KB.  Put the callee well beyond that and check
# that the link succeeds by routing the call through a long-branch thunk rather
# than failing with a relocation overflow.

  .text
  .globl _start
  .type _start,@function
_start:
  bl far_away, %r2
  nop
  bl farther, %r2
  nop
  bv,n %r0(%r2)
  .size _start, .-_start

# Push the callee out of PCREL17F range.
  .space 0x60000

  .globl far_away
  .type far_away,@function
far_away:
  bv,n %r0(%r2)
  .size far_away, .-far_away

# A second callee whose low 11 bits have 0x400 set and whose bits 11-13 are
# nonzero: the ldo must add back exactly what the ldil dropped.
  .space 0xd1c
  .globl farther
  .type farther,@function
farther:
  bv,n %r0(%r2)
  .size farther, .-farther

# The thunks are placed ahead of the caller.  Each materialises its callee's
# address -- 257 << 11 plus 1536 is 0x80e00 -- and branches to it.
# CHECK-LABEL: <__parisc_long_thunk_farther>:
# CHECK-NEXT:   ldil 257, %r1
# CHECK-NEXT:   ldo 1536(%r1), %r1
# CHECK-NEXT:   bv,n %r0(%r1)
#
# And 256 << 11 plus 224 is 0x800e0.
# CHECK-LABEL: <__parisc_long_thunk_far_away>:
# CHECK-NEXT:   ldil 256, %r1
# CHECK-NEXT:   ldo 224(%r1), %r1
# CHECK-NEXT:   bv,n %r0(%r1)
#
# And the call now reaches the thunk rather than overflowing PCREL17F.
# CHECK-LABEL: <_start>:
# CHECK-NEXT:   bl
# CHECK-NEXT:   nop
# CHECK-NEXT:   bl
# CHECK-NEXT:   nop
#
# CHECK-LABEL: <far_away>:
# CHECK:       80e00 <farther>:
