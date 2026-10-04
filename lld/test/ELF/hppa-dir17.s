# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld %t.o --defsym=far=0x12744 -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s
# RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t64.o
# RUN: ld.lld %t64.o --defsym=far=0x12744 -o %t64
# RUN: llvm-objdump -d --no-show-raw-insn %t64 | FileCheck %s

## be and be,l reach another space through a base register and a 17-bit
## displacement.  With R%sym the base register holds L%sym, from the ldil of
## the pair, and R_PARISC_DIR17R is the eleven bits below the split: for
## 0x12744, 0x744.  With a bare symbol and %r0 R_PARISC_DIR17F is the whole
## address.  GNU ld gives the same words.

# CHECK:      ldil 36, %r1
# CHECK-NEXT: be 1860(%sr4,%r1)
# CHECK-NEXT: be,l 1860(%sr4,%r1), %sr0, %r31
# CHECK-NEXT: be,n 75588(%sr4,%r0)

## The whole address must be a multiple of four and fit seventeen bits of
## words.  GNU ld wraps.
# RUN: not ld.lld %t.o --defsym=far=0x40000 -o /dev/null 2>&1 | \
# RUN:   FileCheck --check-prefix=RANGE %s
# RUN: not ld.lld %t.o --defsym=far=0x12746 -o /dev/null 2>&1 | \
# RUN:   FileCheck --check-prefix=ALIGN %s

# RANGE: error: {{.*}}relocation R_PARISC_DIR17F out of range: 65536 is not in [-65536, 65535]; references 'far'
# ALIGN: error: {{.*}}improper alignment for relocation R_PARISC_DIR17F: 0x12746 is not aligned to 4 bytes

  .text
  .globl _start
  .type _start,@function
_start:
  ldil L%far, %r1
  be R%far(%sr4,%r1)
  ble R%far(%sr4,%r1)
  be,n far(%sr4,%r0)
  .size _start, .-_start
