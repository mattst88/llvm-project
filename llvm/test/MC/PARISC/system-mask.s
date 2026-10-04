// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s

// The system mask that rsm and ssm take is ten bits wide, and its field is
// split: the low five sit where a five-bit field would, the high five above
// them.  Encoding only the low five silently dropped the wide-mode bit, 0x200,
// which is the one the kernel's boot code clears on the way in and sets on the
// way out.  These encodings match hppa2.0-unknown-linux-gnu-as.

	rsm 0x200, %r1
// CHECK: rsm 512,%r1 {{.*}} encoding: [0x02,0x00,0x0e,0x61]
	ssm 0x200, %r0
// CHECK: ssm 512,%r0 {{.*}} encoding: [0x02,0x00,0x0d,0x60]
	rsm 0x1f, %r2
// CHECK: rsm 31,%r2 {{.*}} encoding: [0x00,0x1f,0x0e,0x62]
	ssm 0x1f, %r3
// CHECK: ssm 31,%r3 {{.*}} encoding: [0x00,0x1f,0x0d,0x63]
	rsm 0x3ff, %r4
// CHECK: rsm 1023,%r4 {{.*}} encoding: [0x03,0xff,0x0e,0x64]
