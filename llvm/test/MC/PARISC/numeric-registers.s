// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// GNU as takes a plain number for a general register, and glibc's syscall
// wrappers return with bv,n 0(2).  Every encoding here is what
// hppa2.0-unknown-linux-gnu-as gives.

.ifndef ERR
	bv,n 0(2)
// CHECK: bv,n %r0(%r2)
// CHECK-SAME: encoding: [0xe8,0x40,0xc0,0x02]
	ldo 8(30),30
// CHECK: ldo 8(%r30), %r30
// CHECK-SAME: encoding: [0x37,0xde,0x00,0x10]
	ldw 32(0),3
// CHECK: ldw 32(%r0), %r3
// CHECK-SAME: encoding: [0x48,0x03,0x00,0x40]
	sub 3,4,5
// CHECK: sub %r3, %r4, %r5
// CHECK-SAME: encoding: [0x08,0x83,0x04,0x05]
	addi 5,3,4
// CHECK: addi 5,%r3,%r4
// CHECK-SAME: encoding: [0xb4,0x64,0x00,0x0a]
	mtsp 3,%sr1
// CHECK: mtsp %r3, %sr1
// CHECK-SAME: encoding: [0x00,0x03,0x58,0x20]
	mfsp %sr1,31
// CHECK: mfsp %sr1, %r31
// CHECK-SAME: encoding: [0x00,0x00,0x44,0xbf]

// A parenthesized number with nothing before it is still an expression.
	ldi (4),%r4
// CHECK: ldo 4(%r0), %r4
// CHECK-SAME: encoding: [0x34,0x04,0x00,0x08]
	ldo (8)(3),4
// CHECK: ldo 8(%r3), %r4
// CHECK-SAME: encoding: [0x34,0x64,0x00,0x10]
.else
	sub 32,4,5
// ERR: [[@LINE-1]]:2: error: expected register operands
	ldw 0(32),3
// ERR: [[@LINE-1]]:8: error: expected base register after '('
// A space register is not a general one.
	copy %sr3,%r4
// ERR: [[@LINE-1]]:2: error: expected register operands
.endif
