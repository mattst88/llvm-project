# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld %t.o --defsym=x=0x12748 --defsym=y=0x12754 -o %t
# RUN: llvm-objdump -d %t | FileCheck %s
# RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t64.o
# RUN: ld.lld %t64.o --defsym=x=0x12748 --defsym=y=0x12754 -o %t64
# RUN: llvm-objdump -d %t64 | FileCheck %s

## PA 2.0's fldd, fstd and ldd fix the low three bits of their 14-bit
## displacement and fldw the low two: bit 1 is what tells fldd from ldd.
## R_PARISC_DIR14R writes the R% part around those bits, as GNU ld does;
## writing the whole field turned fldd and fstd into ldd and std.

# CHECK:      ldil 36, %r1
# CHECK-NEXT: 50 24 0e 92 fldd 1864(%r1), %fr4
# CHECK-NEXT: 70 24 0e 92 fstd %fr4, 1864(%r1)
# CHECK-NEXT: 5c 25 0e a8 fldw 1876(%r1), %fr5L
# CHECK-NEXT: 50 22 0e 90 ldd 1864(%r1), %r2
# CHECK-NEXT: 34 23 0e 90 ldo 1864(%r1), %r3

## The R% part keeps the fixed bits only if the address leaves them clear.
# RUN: not ld.lld %t.o --defsym=x=0x1274c --defsym=y=0x12756 -o /dev/null 2>&1 | \
# RUN:   FileCheck --check-prefix=ALIGN %s

# ALIGN:      error: {{.*}}.text+0x4): improper alignment for relocation R_PARISC_DIR14R: 0x74C is not aligned to 8 bytes
# ALIGN-NEXT: error: {{.*}}.text+0x8): improper alignment for relocation R_PARISC_DIR14R: 0x74C is not aligned to 8 bytes
# ALIGN-NEXT: error: {{.*}}.text+0xc): improper alignment for relocation R_PARISC_DIR14R: 0x756 is not aligned to 4 bytes
# ALIGN-NEXT: error: {{.*}}.text+0x10): improper alignment for relocation R_PARISC_DIR14R: 0x74C is not aligned to 8 bytes

  .level 2.0
  .text
  .globl _start
  .type _start,@function
_start:
  ldil L%x, %r1
  fldd R%x(%r1), %fr4
  fstd %fr4, R%x(%r1)
  fldw R%y(%r1), %fr5
  ldd R%x(%r1), %r2
  ldo R%x(%r1), %r3
  .size _start, .-_start
