// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS

// The 17-bit branch and link takes any link register and ,n, and gate (b,gate
// to GNU as) takes ,n.  bl is always the 17-bit form, and prints as bl so that
// it assembles to the same word again: b,l to %r2 is the 22-bit one at
// .level 2.0.  The encodings are GNU as's, in both modes.

	.level 2.0
	b,l 8,%r1
// CHECK: bl 8, %r1
// CHECK-SAME: encoding: [0xe8,0x20,0x00,0x10]
// DIS: bl 0x10, %r1
	bl 8,%r5
// CHECK: bl 8, %r5
// CHECK-SAME: encoding: [0xe8,0xa0,0x00,0x10]
// DIS: bl 0x14, %r5
	b,l 8,%r31
// CHECK: bl 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x00,0x10]
// DIS: bl 0x18, %r31
	b,l,n 8,%r31
// CHECK: bl,n 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x00,0x12]
// DIS: bl,n 0x1c, %r31
	bl,n 8,%r31
// CHECK: bl,n 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x00,0x12]
// DIS: bl,n 0x20, %r31
	b,l,n 8,%r2
// CHECK: b,l,n 8, %r2
// CHECK-SAME: encoding: [0xe8,0x00,0xa0,0x12]
// DIS: b,l,n 0x24, %r2
	bl,n 8,%r2
// CHECK: bl,n 8, %r2
// CHECK-SAME: encoding: [0xe8,0x40,0x00,0x12]
// DIS: bl,n 0x28, %r2
	b,l,n 8,%r0
// CHECK: bl,n 8, %r0
// CHECK-SAME: encoding: [0xe8,0x00,0x00,0x12]
// DIS: b,n 0x2c
	b,gate 8,%r31
// CHECK: gate 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x20,0x10]
// DIS: gate 0x30, %r31
	b,gate,n 8,%r31
// CHECK: gate,n 8, %r31
// CHECK-SAME: encoding: [0xeb,0xe0,0x20,0x12]
// DIS: gate,n 0x34, %r31
	gate,n 8,%r1
// CHECK: gate,n 8, %r1
// CHECK-SAME: encoding: [0xe8,0x20,0x20,0x12]
// DIS: gate,n 0x38, %r1

// blr takes any link register too.
	blr %r4,%r5
// CHECK: blr %r4, %r5
// CHECK-SAME: encoding: [0xe8,0xa4,0x40,0x00]
// DIS: blr %r4, %r5
	blr,n %r4,%r31
// CHECK: blr,n %r4, %r31
// CHECK-SAME: encoding: [0xeb,0xe4,0x40,0x02]
// DIS: blr,n %r4, %r31
