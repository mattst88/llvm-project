// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// GNU as takes a plain number for a general register, and glibc's syscall
// wrappers return with bv,n 0(2).  Every encoding here is what
// hppa2.0-unknown-linux-gnu-as gives.

.ifndef ERR
	bv,n 0(2)
	ldo 8(30),30
	ldw 32(0),3
	sub 3,4,5
	addi 5,3,4
	mtsp 3,%sr1
	mfsp %sr1,31

// A parenthesized number with nothing before it is still an expression.
	ldi (4),%r4
	ldo (8)(3),4
.else
	sub 32,4,5
// ERR: [[@LINE-1]]:2: error: expected register operands
	ldw 0(32),3
// ERR: [[@LINE-1]]:8: error: expected base register after '('
// A space register is not a general one.
	copy %sr3,%r4
// ERR: [[@LINE-1]]:2: error: expected register operands
.endif
