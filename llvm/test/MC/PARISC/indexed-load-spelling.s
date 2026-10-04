// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s

// GNU as takes the indexed loads by PA 2.0's names, the width alone, with a
// register where the displacement goes, and knows the doubleword one by no
// other: there is no lddx.  The assembler took these only with ,s, and the
// printer wrote lddx.  The encodings are GNU as's.

// CHECK: ldwx %r19(%r3), %r28 ; encoding: [0x0c,0x73,0x00,0x9c]
	ldw %r19(%r3),%r28
// CHECK: ldd %r19(%r3), %r28 ; encoding: [0x0c,0x73,0x00,0xdc]
	ldd %r19(%r3),%r28
// CHECK: ldd,m %r19(%r3), %r28 ; encoding: [0x0c,0x73,0x00,0xfc]
	ldd,m %r19(%r3),%r28
// CHECK: ldd,s %r19(%r3), %r28 ; encoding: [0x0c,0x73,0x20,0xdc]
	ldd,s %r19(%r3),%r28
// CHECK: ldbx,sm %r19(%sr2,%r3), %r28 ; encoding: [0x0c,0x73,0xa0,0x3c]
	ldb,sm %r19(%sr2,%r3),%r28
// CHECK: ldd %r19(%sr1,%r3), %r28 ; encoding: [0x0c,0x73,0x40,0xdc]
	ldd %r19(%sr1,%r3),%r28
// CHECK: ldhx,m %r19(%r3), %r28 ; encoding: [0x0c,0x73,0x00,0x7c]
	ldh,m %r19(%r3),%r28
// CHECK: ldwx,sm %r19(%sr3,%r3), %r28 ; encoding: [0x0c,0x73,0xe0,0xbc]
	ldw,s,m %r19(%sr3,%r3),%r28
// The displacement forms are unchanged.
// CHECK: ldw 8(%r3), %r28 ; encoding: [0x0c,0x70,0x10,0x9c]
	ldw 8(%r3),%r28
