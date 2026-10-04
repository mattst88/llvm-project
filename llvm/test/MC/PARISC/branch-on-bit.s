// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// Branch on bit.  A position of %sar is the variable form (opcode 0x30), which
// PA1.x spells bvb.  The doubleword "*" is bit 13, and a doubleword position
// of 32 or more is the word's position: bb,*< r,40 is bb,< r,8.  All expected
// bytes match GNU as byte-for-byte, and the printed forms read back.

// CHECK: bb,< %r3, %sar, 8 ; encoding: [0xc0,0x03,0x40,0x10]
	bvb,< %r3,8
// CHECK: bb,>=,n %r3, %sar, 8 ; encoding: [0xc0,0x03,0xc0,0x12]
	bvb,>=,n %r3,8
// CHECK: bb,< %r3, %sar, 8 ; encoding: [0xc0,0x03,0x40,0x10]
	bb,< %r3,%sar,8
// CHECK: bb,>=,n %r3, %sar, 8 ; encoding: [0xc0,0x03,0xc0,0x12]
	bb,>=,n %r3,%sar,8
// CHECK: bb,*< %r3, %sar, 8 ; encoding: [0xc0,0x03,0x60,0x10]
	bb,*< %r3,%sar,8
// CHECK: bb,*>=,n %r3, %sar, 8 ; encoding: [0xc0,0x03,0xe0,0x12]
	bb,*>=,n %r3,%sar,8
// CHECK: bb,< %r3, 5, 8 ; encoding: [0xc4,0xa3,0x40,0x10]
	bb,< %r3,5,8
// CHECK: bb,>=,n %r3, 31, 8 ; encoding: [0xc7,0xe3,0xc0,0x12]
	bb,>=,n %r3,31,8
// CHECK: bb,*< %r3, 8, 8 ; encoding: [0xc5,0x03,0x60,0x10]
	bb,*< %r3,8,8
// CHECK: bb,< %r3, 8, 8 ; encoding: [0xc5,0x03,0x40,0x10]
	bb,*< %r3,40,8
// CHECK: bb,>=,n %r3, 31, 8 ; encoding: [0xc7,0xe3,0xc0,0x12]
	bb,*>=,n %r3,63,8
// CHECK: bb,*>= %r3, 0, 8 ; encoding: [0xc4,0x03,0xe0,0x10]
	bb,*>= %r3,0,8

.ifdef ERR
// ERR: [[@LINE+1]]:2: error: expected: bvb,cond r, target
	bvb,< %r3,%sar,8
// ERR: [[@LINE+1]]:2: error: expected: bb,cond r, pos, target
	bb,< %r3,%sar,8,9
.endif
