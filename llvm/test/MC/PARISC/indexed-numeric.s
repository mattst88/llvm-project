// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// GNU as reads a plain number where a register-indexed address wants its
// index, so 5(%r3) is %r5(%r3).  The exception is fdc: before .level 2.0 the
// number is the index, and after it the displacement of PA2.0's form, when
// it fits.  All expected bytes match GNU as byte-for-byte.

// CHECK: fdc %r5(%r3) ; encoding: [0x04,0x65,0x12,0x80]
	fdc %r5(%r3)
// CHECK: fdc %r5(%r3) ; encoding: [0x04,0x65,0x12,0x80]
	fdc 5(%r3)
// CHECK: fdc,m %r5(%r3) ; encoding: [0x04,0x65,0x12,0xa0]
	fdc,m 5(%r3)
// CHECK: fdce %r5(%r3) ; encoding: [0x04,0x65,0x12,0xc0]
	fdce 5(%r3)
// CHECK: pdc %r5(%r3) ; encoding: [0x04,0x65,0x13,0x80]
	pdc 5(%r3)
// CHECK: fic %r5(%sr1,%r3) ; encoding: [0x04,0x65,0x42,0x80]
	fic 5(%sr1,%r3)
// CHECK: fice %r5(%sr1,%r3) ; encoding: [0x04,0x65,0x42,0xc0]
	fice 5(%sr1,%r3)
// CHECK: lci %r5(%r3), %r4 ; encoding: [0x04,0x65,0x13,0x04]
	lci 5(%r3),%r4
// CHECK: lpa %r5(%r3), %r4 ; encoding: [0x04,0x65,0x13,0x44]
	lpa 5(%r3),%r4
// CHECK: pdtlb %r5(%r3) ; encoding: [0x04,0x65,0x12,0x00]
	pdtlb 5(%r3)
// CHECK: pitlb %r5(%sr1,%r3) ; encoding: [0x04,0x65,0x42,0x00]
	pitlb 5(%sr1,%r3)
// CHECK: bv %r5(%r3) ; encoding: [0xe8,0x65,0xc0,0x00]
	bv 5(%r3)
// CHECK: ldwx %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x00,0x84]
	ldwx 5(%r3),%r4

// From .level 2.0 on, a number in fdc without ,m is the displacement, zero
// included, and one that does not fit falls back to the register.
	.level 2.0
// CHECK: fdc 5(%r3) ; encoding: [0x04,0x6a,0x32,0x80]
	fdc 5(%r3)
// CHECK: fdc 0(%r3) ; encoding: [0x04,0x60,0x32,0x80]
	fdc 0(%r3)
// CHECK: fdc -16(%sr1,%r3) ; encoding: [0x04,0x61,0x72,0x80]
	fdc -16(%sr1,%r3)
// CHECK: fdc %r16(%r3) ; encoding: [0x04,0x70,0x12,0x80]
	fdc 16(%r3)
// CHECK: fdc,m %r5(%r3) ; encoding: [0x04,0x65,0x12,0xa0]
	fdc,m 5(%r3)
// CHECK: fdc %r5(%r3) ; encoding: [0x04,0x65,0x12,0x80]
	fdc %r5(%r3)
	.level 1.1

.ifdef ERR
	.level 2.0
// ERR: [[@LINE+1]]:2: error: expected: register-indexed address x(base)
	fdc -17(%r3)
	.level 1.1
// ERR: [[@LINE+1]]:2: error: expected: register-indexed address x(base)
	ldwx 32(%r3),%r4
.endif
