# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld -shared %t.o -o %t.so
# RUN: llvm-objdump -d %t.so | FileCheck %s --check-prefix=SO
# RUN: ld.lld -pie %t.o -o %t.pie
# RUN: llvm-objdump -d %t.pie | FileCheck %s --check-prefix=PIE

# A shared object or PIE is not loaded at its link-time address, so a
# long-branch thunk must not materialise that address with ldil/ldo: the
# branch would land in unmapped memory.  It branches relative to itself
# instead, the way GNU ld's long_branch_shared stub does.

  .text
  .globl _start
  .type _start,@function
_start:
  bl far_away, %r2
  nop
  bv,n %r0(%r2)
  .size _start, .-_start

  .space 0x60000

# A local callee, so the call is not routed through the PLT.
  .type far_away,@function
far_away:
  bv,n %r0(%r2)
  .size far_away, .-far_away

# b,l .+8 leaves the thunk's address plus 8 in %r1; the addil and the be add
# the distance from there to far_away: 0x10178 + (192 << 11) + 16 = 0x70188.
# SO-LABEL: 00010170 <__parisc_long_thunk_far_away>:
# SO-NEXT:  10170: e8 20 00 00 bl 0x10178, %r1
# SO-NEXT:  10174: 28 30 40 00 addil 192, %r1
# SO-NEXT:  10178: e0 20 20 22 be,n 16(%sr4,%r1)
# SO-LABEL: <_start>:
# SO-NEXT:  1017c: {{.*}} bl 0x10170, %r2
# SO:       00070188 <far_away>:

# The PIE does not export _start, so its smaller .dynsym puts .text lower:
# 0x10158 + (192 << 11) + 16 = 0x70168.
# PIE-LABEL: 00010150 <__parisc_long_thunk_far_away>:
# PIE-NEXT:  10150: e8 20 00 00 bl 0x10158, %r1
# PIE-NEXT:  10154: 28 30 40 00 addil 192, %r1
# PIE-NEXT:  10158: e0 20 20 22 be,n 16(%sr4,%r1)
# PIE-LABEL: <_start>:
# PIE-NEXT:  1015c: {{.*}} bl 0x10150, %r2
# PIE:       00070168 <far_away>:
