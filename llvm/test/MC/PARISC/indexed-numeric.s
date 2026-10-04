// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// GNU as reads a plain number where a register-indexed address wants its
// index, so 5(%r3) is %r5(%r3).  The exception is fdc: before .level 2.0 the
// number is the index, and after it the displacement of PA2.0's form, when
// it fits.  All expected bytes match GNU as byte-for-byte.

	fdc %r5(%r3)
	fdc 5(%r3)
	fdc,m 5(%r3)
	fdce 5(%r3)
	pdc 5(%r3)
	fic 5(%sr1,%r3)
	fice 5(%sr1,%r3)
	lci 5(%r3),%r4
	lpa 5(%r3),%r4
	pdtlb 5(%r3)
	pitlb 5(%sr1,%r3)
	bv 5(%r3)
	ldwx 5(%r3),%r4

// From .level 2.0 on, a number in fdc without ,m is the displacement, zero
// included, and one that does not fit falls back to the register.
	.level 2.0
	fdc 5(%r3)
	fdc 0(%r3)
	fdc -16(%sr1,%r3)
	fdc 16(%r3)
	fdc,m 5(%r3)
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
