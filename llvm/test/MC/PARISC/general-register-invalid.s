// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --implicit-check-not=error:
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu --defsym=WIDE=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE --implicit-check-not=error:

// An FP register where a general one belongs is an error, as it is for GNU
// as, and not the general register that shares its number.
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	add %fr3,%r4,%r5
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	ldw 8(%fr3),%r4
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	ldw 8(%r3),%fr4
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	mtsar %fr3
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	ldi 5,%fr7
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	bv %r0(%fr2)
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	ldil L%x,%fr1
// CHECK: :[[@LINE+1]]:2: error: expected a general register
	spop2,4,5 %fr3

.ifdef WIDE
// Wide instructions check both register classes: cmpb,* takes GPRC64
// operands and the rest take GPRC.
x:
// WIDE: :[[@LINE+1]]:2: error: expected a general register
	cmpb,*= %fr3,%r4,x
// WIDE: :[[@LINE+1]]:2: error: expected a general register
	cmpb,*<,n %r3,%fr4,x
// WIDE: :[[@LINE+1]]:2: error: expected a general register
	ldd 8(%r3),%fr4
// WIDE: :[[@LINE+1]]:2: error: expected a general register
	std %fr1,8(%r3)
// WIDE: :[[@LINE+1]]:2: error: expected a general register
	extrd,u %fr3,63,8,%r4
// WIDE: :[[@LINE+1]]:2: error: expected a general register
	depd,z %r3,63,8,%fr4
.endif
