# REQUIRES: alpha
# RUN: rm -rf %t && split-file %s %t
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/far.s -o %t/far.o
# RUN: not ld.lld %t/far.o -o /dev/null 2>&1 | FileCheck %s
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %t/tls.s -o %t/tls.o
# RUN: not ld.lld %t/tls.o -o /dev/null 2>&1 | FileCheck %s

## The addend of an R_ALPHA_GPDISP is the distance to the lda. One that leaves
## the section must not be followed, either when applying the relocation or when
## relaxing the TLS call before it.

# CHECK: error: {{.*}}R_ALPHA_GPDISP does not point to an ldah/lda pair

#--- far.s
.globl _start
_start:
  .reloc ., R_ALPHA_GPDISP, 0x70000000
  ldah $29, 0($27)
  lda $29, 0($29)

#--- tls.s
.globl _start
_start:
  lda $16, x($29) !tlsgd!1
  ldq $27, __tls_get_addr($29) !literal!1
  jsr $26, ($27), __tls_get_addr !lituse_tlsgd!1
  .reloc ., R_ALPHA_GPDISP, -16
  ldah $29, 0($26)
  lda $29, 0($29)

.globl __tls_get_addr
__tls_get_addr:
  ret

.section .tdata,"awT",@progbits
x:
  .quad 0
