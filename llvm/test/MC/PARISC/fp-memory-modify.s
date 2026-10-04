// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// FP loads and stores with base modify are one instruction each, so they can
// sit in a delay slot.  The encodings are GNU as's.
// CHECK: fldw,ma 4(%r3), %fr4L ; encoding: [0x24,0x68,0x10,0x24]
// DIS: fldw,ma 4(%r3), %fr4L
	fldw,ma 4(%r3),%fr4
// CHECK: fldw,mb -16(%r1), %fr8L ; encoding: [0x24,0x21,0x30,0x28]
// DIS: fldw,mb -16(%r1), %fr8L
	fldw,mb -16(%r1),%fr8
// CHECK: fstw,ma %fr31L, 15(%r30) ; encoding: [0x27,0xde,0x12,0x3f]
// DIS: fstw,ma %fr31L, 15(%r30)
	fstw,ma %fr31,15(%r30)
// CHECK: fstw,mb %fr4L, -4(%r3) ; encoding: [0x24,0x79,0x32,0x24]
// DIS: fstw,mb %fr4L, -4(%r3)
	fstw,mb %fr4,-4(%r3)
// CHECK: fldd,ma 8(%r3), %fr4 ; encoding: [0x2c,0x70,0x10,0x24]
// DIS: fldd,ma 8(%r3), %fr4
	fldd,ma 8(%r3),%fr4
// CHECK: fldd,mb -8(%r3), %fr6 ; encoding: [0x2c,0x71,0x30,0x26]
// DIS: fldd,mb -8(%r3), %fr6
	fldd,mb -8(%r3),%fr6
// CHECK: fstd,ma %fr7, 8(%r30) ; encoding: [0x2f,0xd0,0x12,0x27]
// DIS: fstd,ma %fr7, 8(%r30)
	fstd,ma %fr7,8(%r30)
// CHECK: fstd,mb %fr31, -16(%r5) ; encoding: [0x2c,0xa1,0x32,0x3f]
// DIS: fstd,mb %fr31, -16(%r5)
	fstd,mb %fr31,-16(%r5)

// The s-suffixed spellings name the same instructions.
// CHECK: fldw,ma 4(%r3), %fr4L ; encoding: [0x24,0x68,0x10,0x24]
// DIS: fldw,ma 4(%r3), %fr4L
	fldws,ma 4(%r3),%fr4
// CHECK: fstw,mb %fr4L, -4(%r3) ; encoding: [0x24,0x79,0x32,0x24]
// DIS: fstw,mb %fr4L, -4(%r3)
	fstws,mb %fr4,-4(%r3)
// CHECK: fstd,mb %fr31, -16(%r5) ; encoding: [0x2c,0xa1,0x32,0x3f]
// DIS: fstd,mb %fr31, -16(%r5)
	fstds,mb %fr31,-16(%r5)
