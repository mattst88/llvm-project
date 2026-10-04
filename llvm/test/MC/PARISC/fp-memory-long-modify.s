// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// fldw, fstw, fldd and fstd with ,ma or ,mb take PA 2.0's long form when the
// displacement does not fit the short one's five bits, as GNU as does: fldw
// and fstw at majors 0x16 and 0x1e, fldd and fstd at 0x14 and 0x1c with bit 3
// set.  Bit 2 is ,mb, and either completer takes either sign.  The encodings
// are GNU as's, in both modes.

	fldw,ma 16(%r3),%fr4
// CHECK: fldw,ma 16(%r3), %fr4L
// CHECK-SAME: encoding: [0x58,0x64,0x00,0x20]
// DIS: fldw,ma 16(%r3), %fr4L
	fldw,mb -16(%r3),%fr4
// CHECK: fldw,mb -16(%r3), %fr4L
// CHECK-SAME: encoding: [0x24,0x61,0x30,0x24]
// DIS: fldw,mb -16(%r3), %fr4L
	fldw,ma 1000(%r3),%fr5
// CHECK: fldw,ma 1000(%r3), %fr5L
// CHECK-SAME: encoding: [0x58,0x65,0x07,0xd0]
// DIS: fldw,ma 1000(%r3), %fr5L
	fldw,mb -1000(%r3),%fr5
// CHECK: fldw,mb -1000(%r3), %fr5L
// CHECK-SAME: encoding: [0x58,0x65,0x38,0x35]
// DIS: fldw,mb -1000(%r3), %fr5L
	fldw,ma -1000(%r3),%fr6
// CHECK: fldw,ma -1000(%r3), %fr6L
// CHECK-SAME: encoding: [0x58,0x66,0x38,0x31]
// DIS: fldw,ma -1000(%r3), %fr6L
	fldw,mb 1000(%r3),%fr6
// CHECK: fldw,mb 1000(%r3), %fr6L
// CHECK-SAME: encoding: [0x58,0x66,0x07,0xd4]
// DIS: fldw,mb 1000(%r3), %fr6L
	fstw,ma %fr7,4096(%r4)
// CHECK: fstw,ma %fr7L, 4096(%r4)
// CHECK-SAME: encoding: [0x78,0x87,0x20,0x00]
// DIS: fstw,ma %fr7L, 4096(%r4)
	fstw,mb %fr7,-4096(%r4)
// CHECK: fstw,mb %fr7L, -4096(%r4)
// CHECK-SAME: encoding: [0x78,0x87,0x20,0x05]
// DIS: fstw,mb %fr7L, -4096(%r4)
	fstw,mb %fr8,4096(%r4)
// CHECK: fstw,mb %fr8L, 4096(%r4)
// CHECK-SAME: encoding: [0x78,0x88,0x20,0x04]
// DIS: fstw,mb %fr8L, 4096(%r4)
	fstw,ma %fr8,-8192(%r4)
// CHECK: fstw,ma %fr8L, -8192(%r4)
// CHECK-SAME: encoding: [0x78,0x88,0x00,0x01]
// DIS: fstw,ma %fr8L, -8192(%r4)
	fldd,ma 1000(%r3),%fr9
// CHECK: fldd,ma 1000(%r3), %fr9
// CHECK-SAME: encoding: [0x50,0x69,0x07,0xda]
// DIS: fldd,ma 1000(%r3), %fr9
	fldd,mb -1000(%r3),%fr9
// CHECK: fldd,mb -1000(%r3), %fr9
// CHECK-SAME: encoding: [0x50,0x69,0x38,0x3f]
// DIS: fldd,mb -1000(%r3), %fr9
	fldd,mb 1000(%r3),%fr10
// CHECK: fldd,mb 1000(%r3), %fr10
// CHECK-SAME: encoding: [0x50,0x6a,0x07,0xde]
// DIS: fldd,mb 1000(%r3), %fr10
	fstd,ma %fr11,8184(%r5)
// CHECK: fstd,ma %fr11, 8184(%r5)
// CHECK-SAME: encoding: [0x70,0xab,0x3f,0xfa]
// DIS: fstd,ma %fr11, 8184(%r5)
	fstd,mb %fr11,-8192(%r5)
// CHECK: fstd,mb %fr11, -8192(%r5)
// CHECK-SAME: encoding: [0x70,0xab,0x00,0x0f]
// DIS: fstd,mb %fr11, -8192(%r5)
	fstd,ma %fr12,-64(%r5)
// CHECK: fstd,ma %fr12, -64(%r5)
// CHECK-SAME: encoding: [0x70,0xac,0x3f,0x8b]
// DIS: fstd,ma %fr12, -64(%r5)
