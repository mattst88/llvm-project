// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s

// rfi,r also restores the shadow registers; rfir is GNU as's other name for
// it.  The encodings are GNU as's.

	rfi
// CHECK: rfi {{.*}} encoding: [0x00,0x00,0x0c,0x00]
	rfi,r
// CHECK: rfi,r {{.*}} encoding: [0x00,0x00,0x0c,0xa0]
	rfir
// CHECK: rfi,r {{.*}} encoding: [0x00,0x00,0x0c,0xa0]
