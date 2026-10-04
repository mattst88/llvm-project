// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s

// GNU as gives a plain load or store whose space is a bare number, off(0,base)
// as libgcrypt's mpih-lshift writes it, the long form even when the
// displacement fits in five bits; %srN, or no space, gets the short form, as
// does the explicit short mnemonic.  Every encoding is what
// hppa2.0-unknown-linux-gnu-as gives.

	stw %r20,-4(0,%r26)
// CHECK: stw %r20, -4(%r26)
// CHECK-SAME: encoding: [0x6b,0x54,0x3f,0xf9]
	stw %r20,-4(1,%r26)
// CHECK: stw %r20, -4(%sr1,%r26)
// CHECK-SAME: encoding: [0x6b,0x54,0x7f,0xf9]
	ldw 0(0,%r26),%r20
// CHECK: ldw 0(%r26), %r20
// CHECK-SAME: encoding: [0x4b,0x54,0x00,0x00]
	ldh 2(1,%r26),%r20
// CHECK: ldh 2(%sr1,%r26), %r20
// CHECK-SAME: encoding: [0x47,0x54,0x40,0x04]
	sth %r20,2(0,%r26)
// CHECK: sth %r20, 2(%r26)
// CHECK-SAME: encoding: [0x67,0x54,0x00,0x04]

	stw %r20,-4(%sr0,%r26)
// CHECK: stw %r20, -4(%sr0,%r26)
// CHECK-SAME: encoding: [0x0f,0x54,0x12,0x99]
	stw %r20,-4(%sr1,%r26)
// CHECK: stw %r20, -4(%sr1,%r26)
// CHECK-SAME: encoding: [0x0f,0x54,0x52,0x99]
	ldw -4(%sr0,%r26),%r20
// CHECK: ldw -4(%sr0,%r26), %r20
// CHECK-SAME: encoding: [0x0f,0x59,0x10,0x94]
	ldh 2(%sr2,%r26),%r20
// CHECK: ldh 2(%sr2,%r26), %r20
// CHECK-SAME: encoding: [0x0f,0x44,0x90,0x54]
	stws %r20,-4(0,%r26)
// CHECK: stw %r20, -4(%sr0,%r26)
// CHECK-SAME: encoding: [0x0f,0x54,0x12,0x99]
	ldws -4(0,%r26),%r20
// CHECK: ldw -4(%sr0,%r26), %r20
// CHECK-SAME: encoding: [0x0f,0x59,0x10,0x94]
