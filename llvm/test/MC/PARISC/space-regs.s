// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s

// The space number is stored rotated, ((sr & 3) << 1) | (sr >> 2).
// CHECK: mtsp %r4, %sr3 ; encoding: [0x00,0x04,0xd8,0x20]
	mtsp %r4,%sr3
// CHECK: mtsp %r5, %sr7 ; encoding: [0x00,0x05,0xf8,0x20]
	mtsp %r5, %sr7
// CHECK: mtsp %r4, %sr3 ; encoding: [0x00,0x04,0xd8,0x20]
	mtsp %r4,3
// CHECK: mfsp %sr3, %r4 ; encoding: [0x00,0x00,0xc4,0xa4]
	mfsp %sr3,%r4
// CHECK: mfsp %sr7, %r5 ; encoding: [0x00,0x00,0xe4,0xa5]
	mfsp %sr7,%r5
