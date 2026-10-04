// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -mattr=+pa20 --show-encoding %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,PA20
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,PA20

// b,l to %r2 has PA2.0's 22-bit form, so GNU as writes it only from .level
// 2.0 on; before that, and on a narrow target with no .level, it writes the
// 17-bit form, as for any other link register.  The wide target starts at
// 2.0w.  All expected bytes match GNU as byte-for-byte.

// NARROW: bl 8, %r2 ; encoding: [0xe8,0x40,0x00,0x10]
// PA20: b,l 8, %r2 ; encoding: [0xe8,0x00,0xa0,0x10]
	b,l 8,%rp
// CHECK: bl 8, %r31 ; encoding: [0xeb,0xe0,0x00,0x10]
	b,l 8,%r31

	.level 1.1
// CHECK: bl 8, %r2 ; encoding: [0xe8,0x40,0x00,0x10]
	b,l 8,%r2

	.level 2.0
// CHECK: b,l 8, %r2 ; encoding: [0xe8,0x00,0xa0,0x10]
	b,l 8,%r2

	.LEVEL 1.0
// CHECK: bl 8, %r2 ; encoding: [0xe8,0x40,0x00,0x10]
	b,l 8,%r2

	.level 2.0w
// CHECK: b,l 8, %r2 ; encoding: [0xe8,0x00,0xa0,0x10]
	b,l 8,%r2
