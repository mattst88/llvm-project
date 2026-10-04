# REQUIRES: parisc
# RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld %t.o --defsym=extern_data=0x20000 -o %t
# RUN: llvm-objdump -d %t | FileCheck %s
# RUN: llvm-readobj -h %t | FileCheck --check-prefix=HEADER %s

# HEADER: Class: 32-bit
# HEADER: DataEncoding: BigEndian
# HEADER: Machine: EM_PARISC

  .text
  .globl _start
  .type _start,@function
_start:
  bl callee, %r2
  nop
  ldil L%extern_data, %r1
  ldo R%extern_data(%r1), %r1
  bv,n %r0(%r2)
  .size _start, .-_start

  .globl callee
  .type callee,@function
callee:
  bv,n %r0(%r2)
  .size callee, .-callee

# CHECK-LABEL: <_start>:
#
# R_PARISC_PCREL17F.  The ABI resolves these as S + A - P - 8 with the
# displacement counted in words and scattered across the instruction, so for a
# call from 0x200b4 to 0x200c8 the stored value is
#   (0x200c8 - 0x200b4 - 8) >> 2 == 3
# which assemble17 places in bits 12:3, giving a low byte of 0x18.  The
# disassembler does not reassemble the scattered field into an absolute target,
# so check the encoding.
# CHECK:      200b4: e8 40 00 18  	bl
# CHECK-NEXT: 200b8: 08 00 02 40  	nop
#
# R_PARISC_DIR21L and R_PARISC_DIR14R: extern_data is 0x20000, so the high part
# is 0x20000 >> 11 == 0x40 and the low part, the eleven bits below it, is zero.
# CHECK-NEXT: 200bc: 20 30 00 00  	ldil	64, %r1
# CHECK-NEXT: 200c0: 34 21 00 00  	ldo	0(%r1), %r1
# CHECK-NEXT: 200c4: e8 40 c0 02  	bv,n	%r0(%r2)
#
# CHECK-LABEL: <callee>:
# CHECK-NEXT: 200c8: e8 40 c0 02  	bv,n	%r0(%r2)
