// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// The doubleword extract and deposit at the position in %sar: bit 9 set, and
// the length's top bit in bit 8.  Their conditions print with the '*' GNU as
// requires of a doubleword condition.  Every encoding here is what
// hppa64-unknown-linux-gnu-as gives, and GNU as reads back each line as
// printed.

	extrd,u %r4,%sar,5,%r6
// CHECK: extrd,u %r4, %sar, 5, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x12,0x1b]
	extrd,s %r4,%sar,64,%r6
// CHECK: extrd,s %r4, %sar, 64, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x17,0x00]
	extrd,u %r4,%sar,1,%r6
// CHECK: extrd,u %r4, %sar, 1, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x12,0x1f]
	extrd,u %r4,%sar,32,%r6
// CHECK: extrd,u %r4, %sar, 32, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x12,0x00]
	extrd,s %r4,%sar,33,%r6
// CHECK: extrd,s %r4, %sar, 33, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x17,0x1f]
	extrd,u,*= %r4,%sar,5,%r6
// CHECK: extrd,u,*= %r4, %sar, 5, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x32,0x1b]
	extrd,s,*ev %r4,%sar,63,%r6
// CHECK: extrd,s,*ev %r4, %sar, 63, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0xf7,0x01]
	depd %r4,%sar,10,%r6
// CHECK: depd %r4, %sar, 10, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0x06,0x16]
	depd,z %r4,%sar,64,%r6
// CHECK: depd,z %r4, %sar, 64, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0x03,0x00]
	depd,z,*<> %r4,%sar,33,%r6
// CHECK: depd,z,*<> %r4, %sar, 33, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0xa3,0x1f]
	depdi 5,%sar,10,%r6
// CHECK: depdi 5, %sar, 10, %r6
// CHECK-SAME: encoding: [0xd4,0xca,0x16,0x16]
	depdi,z -16,%sar,1,%r6
// CHECK: depdi,z -16, %sar, 1, %r6
// CHECK-SAME: encoding: [0xd4,0xc1,0x12,0x1f]
	depdi,z,*od 15,%sar,32,%r6
// CHECK: depdi,z,*od 15, %sar, 32, %r6
// CHECK-SAME: encoding: [0xd4,0xde,0x72,0x00]
	extrw,u %r4,%sar,5,%r6
// CHECK: extrw,u %r4, %sar, 5, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x10,0x1b]
	shrpd %r4,%r5,%sar,%r6
// CHECK: shrpd %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x02,0x06]

// DIS: 0: extrd,u %r4, %sar, 5, %r6
// DIS: 4: extrd,s %r4, %sar, 64, %r6
// DIS: 8: extrd,u %r4, %sar, 1, %r6
// DIS: c: extrd,u %r4, %sar, 32, %r6
// DIS: 10: extrd,s %r4, %sar, 33, %r6
// DIS: 14: extrd,u,*= %r4, %sar, 5, %r6
// DIS: 18: extrd,s,*ev %r4, %sar, 63, %r6
// DIS: 1c: depd %r4, %sar, 10, %r6
// DIS: 20: depd,z %r4, %sar, 64, %r6
// DIS: 24: depd,z,*<> %r4, %sar, 33, %r6
// DIS: 28: depdi 5, %sar, 10, %r6
// DIS: 2c: depdi,z -16, %sar, 1, %r6
// DIS: 30: depdi,z,*od 15, %sar, 32, %r6
// DIS: 34: extrw,u %r4, %sar, 5, %r6
// DIS: 38: shrpd %r4, %r5, %sar, %r6
