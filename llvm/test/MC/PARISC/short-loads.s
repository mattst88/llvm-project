// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// The short loads with base modify (ldbs/ldhs/ldws ,ma/,mb), the absolute
// loads (ldwa, ldwas, ldwax, ldda), ldcws, ldcwx and ldcd, stwa and stda, and
// PA2.0's probe,r/probe,w/probei,r/probei,w spellings of prober/probew/
// proberi/probewi.  All expected bytes match GNU as byte-for-byte.

// CHECK: ldw,ma 4(%r3), %r4 ; encoding: [0x0c,0x68,0x10,0xa4]
	ldws,ma 4(%r3),%r4
// CHECK: ldw,mb -4(%sr1,%r3), %r4 ; encoding: [0x0c,0x79,0x70,0xa4]
	ldws,mb -4(%sr1,%r3),%r4
// CHECK: ldw 4(%sr1,%r3), %r4 ; encoding: [0x0c,0x68,0x50,0x84]
	ldws 4(%sr1,%r3),%r4
// CHECK: ldh,ma 2(%r3), %r4 ; encoding: [0x0c,0x64,0x10,0x64]
	ldhs,ma 2(%r3),%r4
// CHECK: ldb,mb 1(%r3), %r4 ; encoding: [0x0c,0x62,0x30,0x24]
	ldbs,mb 1(%r3),%r4
// CHECK: stw,ma %r4, 4(%sr1,%r3) ; encoding: [0x0c,0x64,0x52,0xa8]
	stws,ma %r4,4(%sr1,%r3)
// CHECK: ldcw 0(%r3), %r4 ; encoding: [0x0c,0x60,0x11,0xc4]
	ldcws 0(%r3),%r4
// CHECK: ldcw,co 0(%r3), %r4 ; encoding: [0x0c,0x60,0x15,0xc4]
	ldcws,co 0(%r3),%r4
// CHECK: ldcwx %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x01,0xc4]
	ldcwx %r5(%r3),%r4
// CHECK: ldcwx,s %r5(%sr1,%r3), %r4 ; encoding: [0x0c,0x65,0x61,0xc4]
	ldcwx,s %r5(%sr1,%r3),%r4
// CHECK: ldcw 0(%r3), %r4 ; encoding: [0x0c,0x60,0x11,0xc4]
	ldcw 0(%r3),%r4
// CHECK: prober (%r3), %r4, %r5 ; encoding: [0x04,0x64,0x11,0x85]
	probe,r (%r3),%r4,%r5
// CHECK: prober (%sr1,%r3), %r4, %r5 ; encoding: [0x04,0x64,0x51,0x85]
	probe,r (%sr1,%r3),%r4,%r5
// CHECK: probewi (%sr2,%r3), 3, %r5 ; encoding: [0x04,0x63,0xb1,0xc5]
	probei,w (%sr2,%r3),3,%r5
// CHECK: probew (%r3), %r4, %r5 ; encoding: [0x04,0x64,0x11,0xc5]
	probe,w (%r3),%r4,%r5
// CHECK: prober (%sr1,%r3), %r4, %r5 ; encoding: [0x04,0x64,0x51,0x85]
	prober (%sr1,%r3),%r4,%r5
// CHECK: probewi (%r3), 3, %r5 ; encoding: [0x04,0x63,0x31,0xc5]
	probewi (%r3),3,%r5
// CHECK: ldwa 4(%r3), %r4 ; encoding: [0x0c,0x68,0x11,0x84]
	ldwa 4(%r3),%r4
// CHECK: ldwax %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x01,0x84]
	ldwax %r5(%r3),%r4
// CHECK: ldwa 4(%r3), %r4 ; encoding: [0x0c,0x68,0x11,0x84]
	ldwas 4(%r3),%r4
// CHECK: stwa %r4, 4(%r3) ; encoding: [0x0c,0x64,0x13,0x88]
	stwas %r4,4(%r3)
// CHECK: ldcwx,sm %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x21,0xe4]
	ldcwx,sm %r5(%r3),%r4
// CHECK: ldwa,ma 4(%r3), %r4 ; encoding: [0x0c,0x68,0x11,0xa4]
	ldwa,ma 4(%r3),%r4
// CHECK: stwa,mb %r4, -4(%r3) ; encoding: [0x0c,0x64,0x33,0xb9]
	stwa,mb %r4,-4(%r3)
// CHECK: stwa %r4, 4(%r3) ; encoding: [0x0c,0x64,0x13,0x88]
	stwa %r4,4(%r3)

// PA 2.0's doubleword ldda, ldcd and stda, and the register-indexed ldwa and
// ldcw spelled without the x.
// CHECK: ldda 8(%r3), %r4 ; encoding: [0x0c,0x70,0x11,0x04]
	ldda 8(%r3),%r4
// CHECK: ldda,ma 8(%r3), %r4 ; encoding: [0x0c,0x70,0x11,0x24]
	ldda,ma 8(%r3),%r4
// CHECK: ldda,mb -8(%r3), %r4 ; encoding: [0x0c,0x71,0x31,0x24]
	ldda,mb -8(%r3),%r4
// CHECK: ldda,ma 0(%r3), %r4 ; encoding: [0x0c,0x60,0x11,0x24]
	ldda,o 0(%r3),%r4
// CHECK: ldda,sl 8(%r3), %r4 ; encoding: [0x0c,0x70,0x19,0x04]
	ldda,sl 8(%r3),%r4
// CHECK: ldda %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x01,0x04]
	ldda %r5(%r3),%r4
// CHECK: ldda,sm %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x21,0x24]
	ldda,sm %r5(%r3),%r4
// CHECK: ldcd 8(%r3), %r4 ; encoding: [0x0c,0x70,0x11,0x44]
	ldcd 8(%r3),%r4
// CHECK: ldcd,co 8(%sr1,%r3), %r4 ; encoding: [0x0c,0x70,0x55,0x44]
	ldcd,co 8(%sr1,%r3),%r4
// CHECK: ldcd,ma 8(%r3), %r4 ; encoding: [0x0c,0x70,0x11,0x64]
	ldcd,ma 8(%r3),%r4
// CHECK: ldcd %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x01,0x44]
	ldcd %r5(%r3),%r4
// CHECK: ldcd,co %r5(%sr2,%r3), %r4 ; encoding: [0x0c,0x65,0x85,0x44]
	ldcd,co %r5(%sr2,%r3),%r4
// CHECK: ldcd,s %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x21,0x44]
	ldcd,s %r5(%r3),%r4
// CHECK: stda %r4, 8(%r3) ; encoding: [0x0c,0x64,0x13,0xd0]
	stda %r4,8(%r3)
// CHECK: stda,ma %r4, 8(%r3) ; encoding: [0x0c,0x64,0x13,0xf0]
	stda,ma %r4,8(%r3)
// CHECK: stda,mb %r4, -8(%r3) ; encoding: [0x0c,0x64,0x33,0xf1]
	stda,mb %r4,-8(%r3)
// CHECK: stda,ma %r4, 0(%r3) ; encoding: [0x0c,0x64,0x13,0xe0]
	stda,o %r4,0(%r3)
// CHECK: stda,bc %r4, 8(%r3) ; encoding: [0x0c,0x64,0x17,0xd0]
	stda,bc %r4,8(%r3)
// CHECK: ldwax %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x01,0x84]
	ldwa %r5(%r3),%r4
// CHECK: ldwax,s %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x21,0x84]
	ldwa,s %r5(%r3),%r4
// CHECK: ldcwx %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x01,0xc4]
	ldcw %r5(%r3),%r4
// CHECK: ldcwx,co %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x05,0xc4]
	ldcw,co %r5(%r3),%r4

.ifdef ERR
// ERR: [[@LINE+1]]:2: error: immediate must be an integer in the range [-16, 15]
	ldws,ma 16(%r3),%r4
// ERR: [[@LINE+1]]:2: error: immediate must be an integer in the range [-16, 15]
	ldwa -17(%r3),%r4
// ERR: [[@LINE+1]]:2: error: this form takes only %sr0-%sr3
	ldws,mb 4(%sr4,%r3),%r4
// ERR: [[@LINE+1]]:2: error: an absolute load takes no space register
	ldda 8(%sr1,%r3),%r4
// ERR: [[@LINE+1]]:2: error: an absolute load takes no space register
	ldwa %r5(%sr1,%r3),%r4
// ERR: [[@LINE+1]]:2: error: an absolute store takes no space register
	stda %r4,8(%sr1,%r3)
.endif
