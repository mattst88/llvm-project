# REQUIRES: alpha
## An ldah/lda pair reaches from -0x80000000 to 0x7fff7fff bytes. Put gp, which
## is 0x8000 bytes past the start of the GOT, just inside and just outside it.
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld --no-relax %t.o -Ttext=0x120000000 --section-start=.got=0x19ffefff8 -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s
# RUN: not ld.lld --no-relax %t.o -Ttext=0x120000000 --section-start=.got=0x19fff0000 \
# RUN:   -o /dev/null 2>&1 | FileCheck %s --check-prefix=ERR

# CHECK:      120000000: ldah $29, 32767($27)
# CHECK-NEXT: 120000004: lda $29, 32760($29)

# ERR: error: {{.*}}gp displacement out of range

.globl _start
_start:
  ldgp $29, 0($27)
  ldq $1, x($29)        !literal
  ret

.data
x: .quad 0
