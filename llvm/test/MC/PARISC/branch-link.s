// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s

// The 17-bit branch and link takes any link register and ,n, and gate (b,gate
// to GNU as) takes ,n.  bl is always the 17-bit form, and prints as bl so that
// it assembles to the same word again: b,l to %r2 is the 22-bit one at
// .level 2.0.  The encodings are GNU as's, in both modes.

	.level 2.0
	b,l 8,%r1
// CHECK: bl 8, %r1
// CHECK-SAME: encoding: [0xe8,0x20,0x00,0x10]
	bl 8,%r5
// CHECK: bl 8, %r5
// CHECK-SAME: encoding: [0xe8,0xa0,0x00,0x10]
	b,l 8,%r31
// CHECK: bl 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x00,0x10]
	b,l,n 8,%r31
// CHECK: bl,n 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x00,0x12]
	bl,n 8,%r31
// CHECK: bl,n 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x00,0x12]
	b,l,n 8,%r2
// CHECK: b,l,n 8, %r2
// CHECK-SAME: encoding: [0xe8,0x00,0xa0,0x12]
	bl,n 8,%r2
// CHECK: bl,n 8, %r2
// CHECK-SAME: encoding: [0xe8,0x40,0x00,0x12]
	b,l,n 8,%r0
// CHECK: bl,n 8, %r0
// CHECK-SAME: encoding: [0xe8,0x00,0x00,0x12]
	b,gate 8,%r31
// CHECK: gate 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x20,0x10]
	b,gate,n 8,%r31
// CHECK: gate,n 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x20,0x12]
	gate,n 8,%r1
// CHECK: gate,n 8, %r1
// CHECK-SAME: encoding: [0xe8,0x20,0x20,0x12]

// blr takes any link register too.
	blr %r4,%r5
// CHECK: blr %r4, %r5
// CHECK-SAME: encoding: [0xe8,0xa4,0x40,0x00]
	blr,n %r4,%r31
// CHECK: blr,n %r4, %r31
// CHECK-SAME: encoding: [0xeb,0xe4,0x40,0x02]
