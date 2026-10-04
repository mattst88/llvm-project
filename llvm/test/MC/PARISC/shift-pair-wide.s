// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// The doubleword shift right pair: by %sar with bit 9 set, or by a constant
// held as 63 minus the shift, its top bit in bit 11.  Every encoding here is
// what hppa64-unknown-linux-gnu-as gives, and GNU as reads back each line as
// printed.

	shrpd %r4,%r5,%sar,%r6
// CHECK: shrpd %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x02,0x06]
	shrpd,*= %r4,%r5,%sar,%r6
// CHECK: shrpd,*= %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x22,0x06]
	shrpd %r4,%r5,0,%r6
// CHECK: shrpd %r4, %r5, 0, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0f,0xe6]
	shrpd %r4,%r5,1,%r6
// CHECK: shrpd %r4, %r5, 1, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0f,0xc6]
	shrpd %r4,%r5,31,%r6
// CHECK: shrpd %r4, %r5, 31, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0c,0x06]
	shrpd %r4,%r5,32,%r6
// CHECK: shrpd %r4, %r5, 32, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x07,0xe6]
	shrpd %r4,%r5,63,%r6
// CHECK: shrpd %r4, %r5, 63, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x04,0x06]
	shrpd,*< %r4,%r5,40,%r6
// CHECK: shrpd,*< %r4, %r5, 40, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x46,0xe6]
	shrpw %r4,%r5,5,%r6
// CHECK: shrpw %r4, %r5, 5, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x0b,0x46]
	shrpw %r4,%r5,%sar,%r6
// CHECK: shrpw %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x00,0x06]

// DIS: 0: shrpd %r4, %r5, %sar, %r6
// DIS: 4: shrpd,*= %r4, %r5, %sar, %r6
// DIS: 8: shrpd %r4, %r5, 0, %r6
// DIS: c: shrpd %r4, %r5, 1, %r6
// DIS: 10: shrpd %r4, %r5, 31, %r6
// DIS: 14: shrpd %r4, %r5, 32, %r6
// DIS: 18: shrpd %r4, %r5, 63, %r6
// DIS: 1c: shrpd,*< %r4, %r5, 40, %r6
// DIS: 20: shrpw %r4, %r5, 5, %r6
// DIS: 24: shrpw %r4, %r5, %sar, %r6
