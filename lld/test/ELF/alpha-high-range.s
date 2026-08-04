# REQUIRES: alpha
# RUN: rm -rf %t && split-file %s %t
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/gprel.s -o %t/gprel.o
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/tprel.s -o %t/tprel.o
# RUN: not ld.lld %t/gprel.o --defsym far=0x400000000 -o /dev/null 2>&1 | FileCheck %s --check-prefix=GPREL
# RUN: not ld.lld %t/tprel.o -o /dev/null 2>&1 | FileCheck %s --check-prefix=TPREL

## An ldah and lda pair reaches 32 bits. The high half is where a value that
## does not fit shows.

# GPREL: error: {{.*}}relocation R_ALPHA_GPRELHIGH out of range: {{.*}} references 'far'
# TPREL: error: {{.*}}relocation R_ALPHA_TPRELHI out of range: {{.*}} references 'x'
# TPREL: error: {{.*}}relocation R_ALPHA_DTPRELHI out of range: {{.*}} references 'x'

#--- gprel.s
.globl _start
_start:
  ldah $1, far($29) !gprelhigh
  lda $1, far($1) !gprellow

#--- tprel.s
.globl _start
_start:
  ldah $1, x+0x100000000($31) !tprelhi
  lda $1, x+0x100000000($1) !tprello
  ldah $1, x+0x100000000($31) !dtprelhi
  lda $1, x+0x100000000($1) !dtprello

.section .tdata,"awT",@progbits
x:
  .quad 0
