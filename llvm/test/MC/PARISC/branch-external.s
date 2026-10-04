// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// be and be,l, the branches between spaces.  ble is PA 1.x's name for be,l,
// whose link registers are always %sr0 and %r31; either takes ,n.  be and be,l
// may leave out the space register, which is then %sr0.  The displacement is
// a signed 17-bit count of words.  The encodings are GNU as's, in both modes,
// and the printed forms assemble again to the same words.

	ble 0(%sr5,%r3)
// CHECK: be,l 0(%sr5,%r3), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x60,0x60,0x00]
// DIS: be,l 0(%sr5,%r3), %sr0, %r31
	ble,n 8(%sr7,%r3)
// CHECK: be,l,n 8(%sr7,%r3), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x60,0xe0,0x12]
// DIS: be,l,n 8(%sr7,%r3), %sr0, %r31
	be,l 16(%sr4,%r1),%sr0,%r31
// CHECK: be,l 16(%sr4,%r1), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x20,0x20,0x20]
// DIS: be,l 16(%sr4,%r1), %sr0, %r31
	be,l,n 16(%sr4,%r1),%sr0,%r31
// CHECK: be,l,n 16(%sr4,%r1), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x20,0x20,0x22]
// DIS: be,l,n 16(%sr4,%r1), %sr0, %r31
	ble -4(%sr0,%r3)
// CHECK: be,l -4(%sr0,%r3), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x7f,0x1f,0xfd]
// DIS: be,l -4(%sr0,%r3), %sr0, %r31
	ble 262140(%sr3,%r3)
// CHECK: be,l 262140(%sr3,%r3), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x7f,0xdf,0xfc]
// DIS: be,l 262140(%sr3,%r3), %sr0, %r31
	be,n 8(%sr0,%r3)
// CHECK: be,n 8(%sr0,%r3)
// CHECK-SAME: encoding: [0xe0,0x60,0x00,0x12]
// DIS: be,n 8(%sr0,%r3)
	be -262144(%sr6,%r2)
// CHECK: be -262144(%sr6,%r2)
// CHECK-SAME: encoding: [0xe0,0x40,0xa0,0x01]
// DIS: be -262144(%sr6,%r2)
	be,n 8(%r3)
// CHECK: be,n 8(%sr0,%r3)
// CHECK-SAME: encoding: [0xe0,0x60,0x00,0x12]
// DIS: be,n 8(%sr0,%r3)
	be,l 12(%r1),%sr0,%r31
// CHECK: be,l 12(%sr0,%r1), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x20,0x00,0x18]
// DIS: be,l 12(%sr0,%r1), %sr0, %r31
	be,l,n -8(%r1),%sr0,%r31
// CHECK: be,l,n -8(%sr0,%r1), %sr0, %r31
// CHECK-SAME: encoding: [0xe4,0x3f,0x1f,0xf7]
// DIS: be,l,n -8(%sr0,%r1), %sr0, %r31
	be 4(%r5)
// CHECK: be 4(%sr0,%r5)
// CHECK-SAME: encoding: [0xe0,0xa0,0x00,0x08]
// DIS: be 4(%sr0,%r5)
