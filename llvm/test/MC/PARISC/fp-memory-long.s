// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// fldd, fstd, fldw and fstw take the short form while the displacement fits
// its five bits and PA 2.0's 14-bit form otherwise, as GNU as does.  The
// encodings are GNU as's.

// CHECK: fldds 8(%r3), %fr4 ; encoding: [0x2c,0x70,0x10,0x04]
// DIS: fldds 8(%r3), %fr4
	fldd 8(%r3),%fr4
// CHECK: fldd 16(%r3), %fr4 ; encoding: [0x50,0x64,0x00,0x22]
// DIS: fldd 16(%r3), %fr4
	fldd 16(%r3),%fr4
// CHECK: fldd 64(%r3), %fr4 ; encoding: [0x50,0x64,0x00,0x82]
// DIS: fldd 64(%r3), %fr4
	fldd 64(%r3),%fr4
// CHECK: fstd %fr4, -64(%r3) ; encoding: [0x70,0x64,0x3f,0x83]
// DIS: fstd %fr4, -64(%r3)
	fstd %fr4,-64(%r3)
// CHECK: fldd 8184(%r3), %fr31 ; encoding: [0x50,0x7f,0x3f,0xf2]
// DIS: fldd 8184(%r3), %fr31
	fldd 8184(%r3),%fr31
// CHECK: fldd -8192(%r3), %fr4 ; encoding: [0x50,0x64,0x00,0x03]
// DIS: fldd -8192(%r3), %fr4
	fldd -8192(%r3),%fr4
// CHECK: fldws 12(%r3), %fr4L ; encoding: [0x24,0x78,0x10,0x04]
// DIS: fldws 12(%r3), %fr4L
	fldw 12(%r3),%fr4
// CHECK: fldw 64(%r3), %fr4L ; encoding: [0x5c,0x64,0x00,0x80]
// DIS: fldw 64(%r3), %fr4L
	fldw 64(%r3),%fr4
// CHECK: fstw %fr4L, -64(%r3) ; encoding: [0x7c,0x64,0x3f,0x81]
// DIS: fstw %fr4L, -64(%r3)
	fstw %fr4,-64(%r3)
// CHECK: fstw %fr31L, 8188(%r3) ; encoding: [0x7c,0x7f,0x3f,0xf8]
// DIS: fstw %fr31L, 8188(%r3)
	fstw %fr31,8188(%r3)
// CHECK: fldw -8192(%r3), %fr5L ; encoding: [0x5c,0x65,0x00,0x01]
// DIS: fldw -8192(%r3), %fr5L
	fldw -8192(%r3),%fr5
