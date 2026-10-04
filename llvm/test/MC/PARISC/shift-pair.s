// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// Shift right pair by %sar or by a constant, which is held as 31 minus the
// shift, with a condition.  shd and vshd are the PA 1.1 names.  A constant 11
// is a shift of 11, not %sar.  Every encoding here is what
// hppa2.0-unknown-linux-gnu-as gives, and GNU as reads back each line as
// printed.

	shrpw %r4,%r5,%sar,%r6
// CHECK: shrpw %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x00,0x06]
	shrpw,= %r4,%r5,%sar,%r6
// CHECK: shrpw,= %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x20,0x06]
	shrpw %r4,%r5,0,%r6
// CHECK: shrpw %r4, %r5, 0, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0b,0xe6]
	shrpw %r4,%r5,1,%r6
// CHECK: shrpw %r4, %r5, 1, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0b,0xc6]
	shrpw %r4,%r5,11,%r6
// CHECK: shrpw %r4, %r5, 11, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0a,0x86]
	shrpw %r4,%r5,31,%r6
// CHECK: shrpw %r4, %r5, 31, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x08,0x06]
	shrpw,<> %r4,%r5,5,%r6
// CHECK: shrpw,<> %r4, %r5, 5, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0xab,0x46]
	shrpw,ev %r4,%r5,5,%r6
// CHECK: shrpw,ev %r4, %r5, 5, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0xeb,0x46]
	shd %r4,%r5,5,%r6
// CHECK: shrpw %r4, %r5, 5, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0b,0x46]
	shd,od %r4,%r5,5,%r6
// CHECK: shrpw,od %r4, %r5, 5, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x6b,0x46]
	vshd %r4,%r5,%r6
// CHECK: shrpw %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x00,0x06]
	vshd,tr %r4,%r5,%r6
// CHECK: shrpw,tr %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x80,0x06]

// DIS: 0: shrpw %r4, %r5, %sar, %r6
// DIS: 4: shrpw,= %r4, %r5, %sar, %r6
// DIS: 8: shrpw %r4, %r5, 0, %r6
// DIS: c: shrpw %r4, %r5, 1, %r6
// DIS: 10: shrpw %r4, %r5, 11, %r6
// DIS: 14: shrpw %r4, %r5, 31, %r6
// DIS: 18: shrpw,<> %r4, %r5, 5, %r6
// DIS: 1c: shrpw,ev %r4, %r5, 5, %r6
// DIS: 20: shrpw %r4, %r5, 5, %r6
// DIS: 24: shrpw,od %r4, %r5, 5, %r6
// DIS: 28: shrpw %r4, %r5, %sar, %r6
// DIS: 2c: shrpw,tr %r4, %r5, %sar, %r6
