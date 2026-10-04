// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// The ,o completer orders a load or store.  It is ,ma by a displacement of 0,
// which GNU as writes for it in both modes, so it prints as that.

	.level 2.0
	ldw,o 0(%r3),%r4
	stw,o %r4,0(%r3)
	ldd,o 0(%r3),%r4
	std,o %r4,0(%r3)
	ldb,o 0(%r3),%r4
	ldh,o 0(%r3),%r4
	stb,o %r4,0(%r3)
	sth,o %r4,0(%r3)
	ldw,o 0(%sr1,%r3),%r4
	fldw,o 0(%r3),%fr4
	fldd,o 0(%r3),%fr4
	fstw,o %fr4,0(%r3)
	fstd,o %fr4,0(%r3)
	ldwa,o 0(%r3),%r4
	stwa,o %r4,0(%r3)
	ldw,o,sl 0(%r3),%r4

.ifdef ERR
// ERR: :[[@LINE+1]]:8: error: the ,o completer takes a displacement of 0
	ldw,o 4(%r3),%r4
// ERR: :[[@LINE+1]]:12: error: the ,o completer takes a displacement of 0
	stw,o %r4,-4(%r3)
// ERR: :[[@LINE+1]]:8: error: the ,o completer takes a displacement of 0
	ldw,o %r5(%r3),%r4
.endif
