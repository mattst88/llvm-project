// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// movb and movib take the shift/extract/deposit conditions: none (never), =,
// <, od, tr, <>, >=, and ev, then an optional ,n.  All expected bytes match
// GNU as byte-for-byte.

	movb %r3,%r26,8
	movb,n %r3,%r26,8
	movb,= %r3,%r26,8
	movb,< %r3,%r26,8
	movb,od %r3,%r26,8
	movb,tr %r3,%r26,8
	movb,<> %r3,%r26,8
	movb,>= %r3,%r26,8
	movb,ev,n %r3,%r26,8
	movib 5,%r26,8
	movib,n -1,%r26,8
	movib,od 5,%r26,8
	movib,ev,n 5,%r26,8

// GNU as has no <=, >, or never here.
.ifdef ERR
// ERR: [[@LINE+1]]:6: error: unknown token in expression
	movb,<= %r3,%r26,8
// ERR: [[@LINE+1]]:6: error: unknown token in expression
	movb,> %r3,%r26,8
// ERR: [[@LINE+1]]:6: error: unknown token in expression
	movb,never %r3,%r26,8
.endif
