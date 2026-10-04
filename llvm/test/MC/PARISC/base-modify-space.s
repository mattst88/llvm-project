// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// ldwm and stwm keep a space register in [15:14], above the 14-bit
// displacement, as the long loads and stores do, and so do PA 2.0's ldw and
// stw with base modify for the sense ldwm and stwm do not have.  ldw,ma and
// stw,mb with a displacement too wide for the short form are ldwm and stwm.
// Every encoding here is what hppa2.0-unknown-linux-gnu-as gives, and GNU as
// reads back each line as printed, under .level 2.0.

	.level 2.0
	ldwm 169(%r2), %r3
// CHECK: ldwm 169(%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x01,0x52]
	ldwm -2248(%r3), %r4
// CHECK: ldwm -2248(%r3), %r4
// CHECK-SAME: encoding: [0x4c,0x64,0x2e,0x71]
	stwm %r4, -2248(%r3)
// CHECK: stwm %r4, -2248(%r3)
// CHECK-SAME: encoding: [0x6c,0x64,0x2e,0x71]
	stwm %r4, 64(%sp)
// CHECK: stwm %r4, 64(%r30)
// CHECK-SAME: encoding: [0x6f,0xc4,0x00,0x80]
	ldwm 8(%sr1,%r2), %r3
// CHECK: ldwm 8(%sr1,%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x40,0x10]
	stwm %r5, -64(%sr3,%r30)
// CHECK: stwm %r5, -64(%sr3,%r30)
// CHECK-SAME: encoding: [0x6f,0xc5,0xff,0x81]
	ldw,ma 1000(%r2), %r3
// CHECK: ldwm 1000(%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x07,0xd0]
	ldw,mb -1000(%r2), %r3
// CHECK: ldwm -1000(%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x38,0x31]
	stw,ma %r4, 1000(%r2)
// CHECK: stwm %r4, 1000(%r2)
// CHECK-SAME: encoding: [0x6c,0x44,0x07,0xd0]
	stw,mb %r4, -1000(%r2)
// CHECK: stwm %r4, -1000(%r2)
// CHECK-SAME: encoding: [0x6c,0x44,0x38,0x31]
	stwm %r1, 8191(%sr2,%r2)
// CHECK: stwm %r1, 8191(%sr2,%r2)
// CHECK-SAME: encoding: [0x6c,0x41,0xbf,0xfe]
	ldwm -8192(%sr3,%r2), %r1
// CHECK: ldwm -8192(%sr3,%r2), %r1
// CHECK-SAME: encoding: [0x4c,0x41,0xc0,0x01]
	ldw,ma 1000(%sr1,%r2), %r3
// CHECK: ldwm 1000(%sr1,%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x47,0xd0]
	ldw,mb 1000(%sr1,%r2), %r3
// CHECK: ldw,mb 1000(%sr1,%r2), %r3
// CHECK-SAME: encoding: [0x5c,0x43,0x47,0xd4]
	ldw,ma -1000(%sr2,%r2), %r3
// CHECK: ldw,ma -1000(%sr2,%r2), %r3
// CHECK-SAME: encoding: [0x5c,0x43,0xb8,0x35]
	ldw,mb -1000(%sr3,%r2), %r3
// CHECK: ldwm -1000(%sr3,%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0xf8,0x31]
	stw,ma %r4, 1000(%sr1,%r2)
// CHECK: stwm %r4, 1000(%sr1,%r2)
// CHECK-SAME: encoding: [0x6c,0x44,0x47,0xd0]
	stw,mb %r4, 1000(%sr1,%r2)
// CHECK: stw,mb %r4, 1000(%sr1,%r2)
// CHECK-SAME: encoding: [0x7c,0x44,0x47,0xd4]
	stw,ma %r4, -1000(%sr1,%r2)
// CHECK: stw,ma %r4, -1000(%sr1,%r2)
// CHECK-SAME: encoding: [0x7c,0x44,0x78,0x35]
	stw,mb %r4, -1000(%sr1,%r2)
// CHECK: stwm %r4, -1000(%sr1,%r2)
// CHECK-SAME: encoding: [0x6c,0x44,0x78,0x31]

// DIS: 0: ldwm 169(%r2), %r3
// DIS: 4: ldwm -2248(%r3), %r4
// DIS: 8: stwm %r4, -2248(%r3)
// DIS: c: stwm %r4, 64(%r30)
// DIS: 10: ldwm 8(%sr1,%r2), %r3
// DIS: 14: stwm %r5, -64(%sr3,%r30)
// DIS: 18: ldwm 1000(%r2), %r3
// DIS: 1c: ldwm -1000(%r2), %r3
// DIS: 20: stwm %r4, 1000(%r2)
// DIS: 24: stwm %r4, -1000(%r2)
// DIS: 28: stwm %r1, 8191(%sr2,%r2)
// DIS: 2c: ldwm -8192(%sr3,%r2), %r1
// DIS: 30: ldwm 1000(%sr1,%r2), %r3
// DIS: 34: ldw,mb 1000(%sr1,%r2), %r3
// DIS: 38: ldw,ma -1000(%sr2,%r2), %r3
// DIS: 3c: ldwm -1000(%sr3,%r2), %r3
// DIS: 40: stwm %r4, 1000(%sr1,%r2)
// DIS: 44: stw,mb %r4, 1000(%sr1,%r2)
// DIS: 48: stw,ma %r4, -1000(%sr1,%r2)
// DIS: 4c: stwm %r4, -1000(%sr1,%r2)
