// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --filetype=obj %s -o %t.o
// RUN: llvm-objdump -dr %t.o | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --filetype=obj %s -o %t64.o
// RUN: llvm-objdump -dr %t64.o | FileCheck %s

// A branch to a label in the same section resolves at assembly time, but the
// displacement may not fit the instruction's field.  Truncating it silently
// sends the branch elsewhere; like GNU as, keep a relocation so the linker
// can reach the target through a stub.

	.text
f:
// CHECK:      bl 0x8, %r2
// CHECK-NEXT: R_PARISC_PCREL17F .Lfar
	bl .Lfar,%r2
// CHECK:      b 0xc
// CHECK-NEXT: R_PARISC_PCREL17F .Lfar
	b .Lfar
// CHECK:      comb,= %r1, %r2, 0x10
// CHECK-NEXT: R_PARISC_PCREL12F .Lfar
	comb,= %r1,%r2,.Lfar
	nop
// An in-range branch still resolves without a relocation.
// CHECK:      comb,= %r1, %r2, 0x18
// CHECK-NOT:  R_PARISC
	comb,= %r1,%r2,.Lnear
	nop
.Lnear:
	.space 0x60000
.Lfar:
	nop
