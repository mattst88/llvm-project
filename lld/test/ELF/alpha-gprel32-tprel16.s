# REQUIRES: alpha
## The 32-bit gp-relative word of a jump table, and the 16-bit thread offsets.
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %s -o %t.o
# RUN: llvm-readobj -r %t.o | FileCheck %s --check-prefix=REL
# RUN: ld.lld %t.o -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s --check-prefix=DIS
# RUN: llvm-readelf -x .rodata %t | FileCheck %s --check-prefix=HEX

## Thread offsets that need more than 16 bits are errors.
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu --defsym BIG=1 %s -o %t2.o
# RUN: not ld.lld %t2.o -o /dev/null 2>&1 | FileCheck %s --check-prefix=ERR

# REL-DAG: R_ALPHA_TPREL16 y
# REL-DAG: R_ALPHA_DTPREL16 y
# REL-DAG: R_ALPHA_GPREL32 .text

## gp is 0x1200101d0 + 0x18018 = 0x1200281e8. The thread pointer is 16 bytes
## before the TLS block, and y is 8 bytes into it.
# DIS:      1200101d0: ldah $29, 2($27)
# DIS-NEXT: 1200101d4: lda $29, -32744($29)
# DIS-NEXT: 1200101d8: lda $1, 24($0)
# DIS-NEXT: 1200101dc: lda $2, 8($0)
# DIS:      <target>:
# DIS-NEXT: 1200101e0: ret

## target - gp is -0x18008, and the next word is 4 more.
# HEX: f87ffeff fc7ffeff

# ERR-DAG: relocation R_ALPHA_TPREL16 out of range: 32792 is not in [-32768, 32767]
# ERR-DAG: relocation R_ALPHA_DTPREL16 out of range: 32776 is not in [-32768, 32767]

.text
.globl _start
_start:
  ldgp $29, 0($27)
  lda $1, y($0)         !tprel
  lda $2, y($0)         !dtprel
target:
  ret

.section .rodata,"a",@progbits
  .gprel32 target
  .gprel32 target+4

.section .tbss,"awT",@nobits
.p2align 3
x: .quad 0
.ifdef BIG
  .skip 0x8000
.endif
y: .quad 0
