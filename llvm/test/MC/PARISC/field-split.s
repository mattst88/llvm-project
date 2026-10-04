// RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
// RUN: llvm-objdump -d %t.o | FileCheck %s

// An L%/R% pair splits at bit 11: the L selector takes what is above it and
// the R selector the eleven bits below, so that 2048 * L + R is the value
// again.  Rounding the two halves apart -- adding 0x400 to the high one and
// taking fourteen bits for the low one -- loses 0x800 whenever bits 11 to 13
// of the value are set, which is what 0x10401 exercises.  GNU as assembles
// this pair as ldil L%10000 / ldo 401.

	.text
foo:
	ldil L%(bar-foo), %r1
	ldo R%(bar-foo)(%r1), %r2
	.space 0x10401 - 8
bar:
	nop

// CHECK-LABEL: <foo>:
// CHECK-NEXT:   ldil 32, %r1
// CHECK-NEXT:   ldo 1025(%r1), %r2
