// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// Wide mode gives fldw's, fstw's, fldd's and fstd's long form the two bits
// above the 14-bit field, as it does ldw's and ldd's, and they reach +-32K.
// The encodings are GNU as's.

fldw 16(%r3),%fr4
// CHECK: fldw 16(%r3), %fr4L
// CHECK-SAME: encoding: [0x5c,0x64,0x00,0x20]
// DIS: fldw 16(%r3), %fr4L
fldw -20(%r3),%fr5
// CHECK: fldw -20(%r3), %fr5L
// CHECK-SAME: encoding: [0x5c,0x65,0x3f,0xd9]
// DIS: fldw -20(%r3), %fr5L
fldw 8188(%r3),%fr6
// CHECK: fldw 8188(%r3), %fr6L
// CHECK-SAME: encoding: [0x5c,0x66,0x3f,0xf8]
// DIS: fldw 8188(%r3), %fr6L
fldw 8192(%r3),%fr7
// CHECK: fldw 8192(%r3), %fr7L
// CHECK-SAME: encoding: [0x5c,0x67,0x40,0x00]
// DIS: fldw 8192(%r3), %fr7L
fldw -8196(%r3),%fr8
// CHECK: fldw -8196(%r3), %fr8L
// CHECK-SAME: encoding: [0x5c,0x68,0x7f,0xf9]
// DIS: fldw -8196(%r3), %fr8L
fldw 32764(%r3),%fr9
// CHECK: fldw 32764(%r3), %fr9L
// CHECK-SAME: encoding: [0x5c,0x69,0xff,0xf8]
// DIS: fldw 32764(%r3), %fr9L
fldw -32768(%r3),%fr10
// CHECK: fldw -32768(%r3), %fr10L
// CHECK-SAME: encoding: [0x5c,0x6a,0xc0,0x01]
// DIS: fldw -32768(%r3), %fr10L
fstw %fr11,16384(%r5)
// CHECK: fstw %fr11L, 16384(%r5)
// CHECK-SAME: encoding: [0x7c,0xab,0x80,0x00]
// DIS: fstw %fr11L, 16384(%r5)
fstw %fr12,-16388(%r5)
// CHECK: fstw %fr12L, -16388(%r5)
// CHECK-SAME: encoding: [0x7c,0xac,0xbf,0xf9]
// DIS: fstw %fr12L, -16388(%r5)
fldd 24(%r3),%fr4
// CHECK: fldd 24(%r3), %fr4
// CHECK-SAME: encoding: [0x50,0x64,0x00,0x32]
// DIS: fldd 24(%r3), %fr4
fldd 8192(%r3),%fr5
// CHECK: fldd 8192(%r3), %fr5
// CHECK-SAME: encoding: [0x50,0x65,0x40,0x02]
// DIS: fldd 8192(%r3), %fr5
fldd -8200(%r3),%fr6
// CHECK: fldd -8200(%r3), %fr6
// CHECK-SAME: encoding: [0x50,0x66,0x7f,0xf3]
// DIS: fldd -8200(%r3), %fr6
fldd 32760(%r3),%fr7
// CHECK: fldd 32760(%r3), %fr7
// CHECK-SAME: encoding: [0x50,0x67,0xff,0xf2]
// DIS: fldd 32760(%r3), %fr7
fldd -32768(%r3),%fr8
// CHECK: fldd -32768(%r3), %fr8
// CHECK-SAME: encoding: [0x50,0x68,0xc0,0x03]
// DIS: fldd -32768(%r3), %fr8
fstd %fr9,16384(%r30)
// CHECK: fstd %fr9, 16384(%r30)
// CHECK-SAME: encoding: [0x73,0xc9,0x80,0x02]
// DIS: fstd %fr9, 16384(%r30)
fstd %fr10,-24(%r30)
// CHECK: fstd %fr10, -24(%r30)
// CHECK-SAME: encoding: [0x73,0xca,0x3f,0xd3]
// DIS: fstd %fr10, -24(%r30)
fstd %fr11,-16392(%r30)
// CHECK: fstd %fr11, -16392(%r30)
// CHECK-SAME: encoding: [0x73,0xcb,0xbf,0xf3]
// DIS: fstd %fr11, -16392(%r30)

// And so do the forms with base modify.
	fldw,ma 20000(%r3),%fr4
// CHECK: fldw,ma 20000(%r3), %fr4L
// CHECK-SAME: encoding: [0x58,0x64,0x9c,0x40]
// DIS: fldw,ma 20000(%r3), %fr4L
	fstw,mb %fr5,-32768(%r3)
// CHECK: fstw,mb %fr5L, -32768(%r3)
// CHECK-SAME: encoding: [0x78,0x65,0xc0,0x05]
// DIS: fstw,mb %fr5L, -32768(%r3)
	fldd,mb 32760(%r3),%fr6
// CHECK: fldd,mb 32760(%r3), %fr6
// CHECK-SAME: encoding: [0x50,0x66,0xff,0xfe]
// DIS: fldd,mb 32760(%r3), %fr6
	fstd,ma %fr7,-20000(%r3)
// CHECK: fstd,ma %fr7, -20000(%r3)
// CHECK-SAME: encoding: [0x70,0x67,0xa3,0xcb]
// DIS: fstd,ma %fr7, -20000(%r3)
