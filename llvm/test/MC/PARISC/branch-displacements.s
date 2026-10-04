// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// A number as a branch target is a byte displacement from the branch plus 8,
// as GNU as reads it, and every field of it is encoded: the sign in bit 0,
// the high bit of the low field in bit 2, and the 17-bit forms' high bits in
// bits 20-16.  Text prints the displacement back; objdump prints the address
// it reaches, as GNU objdump does.  Every encoding and address here is what
// hppa2.0-unknown-linux-gnu-as and its objdump give.

	comb,= %r19,%r0,1684
// CHECK: cmpb,= %r19, %r0, 1684
// CHECK-SAME: encoding: [0x80,0x13,0x2d,0x28]
	comb,<> %r19,%r0,-8
// CHECK: cmpb,<> %r19, %r0, -8
// CHECK-SAME: encoding: [0x88,0x13,0x3f,0xf5]
	comb,=,n %r1,%r2,8188
// CHECK: cmpb,=,n %r1, %r2, 8188
// CHECK-SAME: encoding: [0x80,0x41,0x3f,0xfe]
	comb,= %r1,%r2,-8192
// CHECK: cmpb,= %r1, %r2, -8192
// CHECK-SAME: encoding: [0x80,0x41,0x20,0x01]
	cmpb,< %r3,%r4,-4
// CHECK: cmpb,< %r3, %r4, -4
// CHECK-SAME: encoding: [0x80,0x83,0x5f,0xfd]
	cmpib,<> 5,%r4,40
// CHECK: cmpib,<> 5, %r4, 40
// CHECK-SAME: encoding: [0x8c,0x8a,0x20,0x50]
	cmpib,= -3,%r4,-100
// CHECK: cmpib,= -3, %r4, -100
// CHECK-SAME: encoding: [0x84,0x9b,0x3f,0x3d]
	movb,= %r3,%r4,12
// CHECK: movb,= %r3, %r4, 12
// CHECK-SAME: encoding: [0xc8,0x83,0x20,0x18]
	movib,<,n 3,%r4,-12
// CHECK: movib,<,n 3, %r4, -12
// CHECK-SAME: encoding: [0xcc,0x86,0x5f,0xef]
	bb,< %r3,5,-4000
// CHECK: bb,< %r3, 5, -4000
// CHECK-SAME: encoding: [0xc4,0xa3,0x40,0xc5]
	addib,<> -1,%r4,-8
// CHECK: addib,<> -1, %r4, -8
// CHECK-SAME: encoding: [0xac,0x9f,0x3f,0xf5]
	b 1684
// CHECK: b 1684
// CHECK-SAME: encoding: [0xe8,0x00,0x0d,0x28]
	b -8
// CHECK: b -8
// CHECK-SAME: encoding: [0xe8,0x1f,0x1f,0xf5]
	b,n 262140
// CHECK: b,n 262140
// CHECK-SAME: encoding: [0xe8,0x1f,0x1f,0xfe]
	b -262144
// CHECK: b -262144
// CHECK-SAME: encoding: [0xe8,0x00,0x00,0x01]
	bl 4096,%r2
// CHECK: bl 4096, %r2
// CHECK-SAME: encoding: [0xe8,0x40,0x00,0x04]
	bl -4,%r2
// CHECK: bl -4, %r2
// CHECK-SAME: encoding: [0xe8,0x5f,0x1f,0xfd]
	b,l -65536,%r31
// CHECK: bl -65536, %r31
// CHECK-SAME: encoding: [0xeb,0xf8,0x00,0x01]
	b 0
// CHECK: b 0
// CHECK-SAME: encoding: [0xe8,0x00,0x00,0x00]
	comb,= %r1,%r2,0
// CHECK: cmpb,= %r1, %r2, 0
// CHECK-SAME: encoding: [0x80,0x41,0x20,0x00]

// DIS: 0: comb,= %r19, %r0, 0x69c
// DIS: 4: comb,<> %r19, %r0, 0x4
// DIS: 8: comb,=,n %r1, %r2, 0x200c
// DIS: c: comb,= %r1, %r2, 0xffffe014
// DIS: 10: comb,< %r3, %r4, 0x14
// DIS: 14: cmpib,<> 5, %r4, 0x44
// DIS: 18: cmpib,= -3, %r4, 0xffffffbc
// DIS: 1c: movb,= %r3, %r4, 0x30
// DIS: 20: movib,<,n 3, %r4, 0x1c
// DIS: 24: bb,< %r3, 5, 0xfffff08c
// DIS: 28: addib,<> -1, %r4, 0x28
// DIS: 2c: b 0x6c8
// DIS: 30: b 0x30
// DIS: 34: b,n 0x40038
// DIS: 38: b 0xfffc0040
// DIS: 3c: bl 0x1044, %r2
// DIS: 40: bl 0x44, %r2
// DIS: 48: b 0x50
// DIS: 4c: comb,= %r1, %r2, 0x54
