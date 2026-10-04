// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// A long load or store at off(sr,base) keeps the space register in [15:14],
// above the 14-bit displacement.  A displacement that fits in five bits takes
// the short form instead, and %sr0 is the field's zero, which is the form
// without one.  Every encoding here is what hppa2.0-unknown-linux-gnu-as
// gives, ldd and std under .level 2.0, and GNU as reads back each line as
// printed.

	ldw 6400(%sr1,%r3),%r5
// CHECK: ldw 6400(%sr1,%r3), %r5
// CHECK-SAME: encoding: [0x48,0x65,0x72,0x00]
	ldh -100(%sr2,%r4),%r6
// CHECK: ldh -100(%sr2,%r4), %r6
// CHECK-SAME: encoding: [0x44,0x86,0xbf,0x39]
	ldb 16(%sr3,%r7),%r8
// CHECK: ldb 16(%sr3,%r7), %r8
// CHECK-SAME: encoding: [0x40,0xe8,0xc0,0x20]
	stw %r1,6400(%sr1,%r3)
// CHECK: stw %r1, 6400(%sr1,%r3)
// CHECK-SAME: encoding: [0x68,0x61,0x72,0x00]
	sth %r1,-8192(%sr2,%r3)
// CHECK: sth %r1, -8192(%sr2,%r3)
// CHECK-SAME: encoding: [0x64,0x61,0x80,0x01]
	stb %r1,8191(%sr3,%r3)
// CHECK: stb %r1, 8191(%sr3,%r3)
// CHECK-SAME: encoding: [0x60,0x61,0xff,0xfe]
	ldw 6400(%sr0,%r3),%r5
// CHECK: ldw 6400(%r3), %r5
// CHECK-SAME: encoding: [0x48,0x65,0x32,0x00]
	ldw 15(%sr1,%r3),%r5
// CHECK: ldw 15(%sr1,%r3), %r5
// CHECK-SAME: encoding: [0x0c,0x7e,0x50,0x85]
	ldw -17(%sr1,%r3),%r5
// CHECK: ldw -17(%sr1,%r3), %r5
// CHECK-SAME: encoding: [0x48,0x65,0x7f,0xdf]
	ldo 8191(%r3),%r4
// CHECK: ldo 8191(%r3), %r4
// CHECK-SAME: encoding: [0x34,0x64,0x3f,0xfe]
	ldi -8192,%r4
// CHECK: ldo -8192(%r0), %r4
// CHECK-SAME: encoding: [0x34,0x04,0x00,0x01]
	ldd 800(%sr1,%r3),%r5
// CHECK: ldd 800(%sr1,%r3), %r5
// CHECK-SAME: encoding: [0x50,0x65,0x46,0x40]
	std %r5,800(%sr2,%r3)
// CHECK: std %r5, 800(%sr2,%r3)
// CHECK-SAME: encoding: [0x70,0x65,0x86,0x40]

// DIS: 0: ldw 6400(%sr1,%r3), %r5
// DIS: 4: ldh -100(%sr2,%r4), %r6
// DIS: 8: ldb 16(%sr3,%r7), %r8
// DIS: c: stw %r1, 6400(%sr1,%r3)
// DIS: 10: sth %r1, -8192(%sr2,%r3)
// DIS: 14: stb %r1, 8191(%sr3,%r3)
// DIS: 18: ldw 6400(%r3), %r5
// DIS: 1c: ldw 15(%sr1,%r3), %r5
// DIS: 20: ldw -17(%sr1,%r3), %r5
// DIS: 24: ldo 8191(%r3), %r4
// DIS: 28: ldo -8192(%r0), %r4
// DIS: 2c: ldd 800(%sr1,%r3), %r5
// DIS: 30: std %r5, 800(%sr2,%r3)
