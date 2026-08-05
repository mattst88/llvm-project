# REQUIRES: alpha
## A !samegp branch relies on the callee using the caller's gp, which does not
## hold when the two files are in different GOT partitions.  GNU ld reports
## "change in gp".  A callee in a file that never involves gp is fine wherever
## that file lands.
# RUN: rm -rf %t && split-file %s %t
# RUN: cat %S/Inputs/alpha-multi-got.s %t/callees.s > %t/big.s
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/big.s -o %t/big.o
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/leaf.s -o %t/leaf.o
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/bad.s -o %t/bad.o
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/good.s -o %t/good.o
# RUN: not ld.lld %t/big.o %t/bad.o -o /dev/null 2>&1 | FileCheck %s --implicit-check-not=error:
# RUN: ld.lld %t/leaf.o %t/big.o %t/good.o -o /dev/null
# RUN: ld.lld %t/big.o %t/good.o %t/leaf.o -o /dev/null

# CHECK: error: {{.*}}bad.o:(.text+0xc): !samegp branch to a function with a different gp: std
# CHECK: error: {{.*}}bad.o:(.text+0x10): !samegp branch to a function with a different gp: nopv

#--- callees.s
.text
.globl std, nopv
.usepv std, std
std:
  ldgp $29, 0($27)
  ret
.usepv nopv, no
nopv:
  ret
#--- leaf.s
.text
.globl leaf
.usepv leaf, no
leaf:
  ret
#--- bad.s
.text
.globl _start
.usepv _start, std
_start:
  ldgp $29, 0($27)
  ldq $1, other($29)    !literal
  bsr $26, std          !samegp
  bsr $26, nopv         !samegp
  ret
.data
other:
  .quad 0
#--- good.s
.text
.globl _start
.usepv _start, std
_start:
  ldgp $29, 0($27)
  ldq $1, other($29)    !literal
  bsr $26, leaf         !samegp
  ret
.data
other:
  .quad 0
