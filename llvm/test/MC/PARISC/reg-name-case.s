// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o %t.o
// RUN: llvm-objdump -d %t.o | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck --check-prefix=ERR %s

// GNU as matches its built-in register names case-insensitively, and takes
// either case for a single-precision half's L or R suffix; gmp's
// sqr_diagonal.asm writes %fr4r and %fr5l.  A .reg alias is a symbol, so its
// case still matters.  Every encoding here is what
// hppa2.0-unknown-linux-gnu-as gives.

// CHECK: 27 28 10 64
	fldws,ma	4(%r25),%fr4r
// CHECK: 27 50 12 25
	fstws,ma	%fr5l,8(%r26)
// CHECK: 27 59 12 45
	fstws		%FR5R,-4(%r26)
// CHECK: 38 84 57 85
	xmpyu		%fr4r,%fr4r,%fr5
// CHECK: 38 c0 40 47
	fcpy,sgl	%Fr6L,%fR7r
// CHECK: 37 5a 00 08
	ldo		4(%R26),%R26
// CHECK: 08 1e 02 43
	copy		%SP,%r3
// CHECK: 30 80 48 08
	fcpy,dbl	%FARG0,%fr8
// CHECK: 00 01 58 20
	mtsp		%r1,%SR1
// CHECK: 01 60 08 a1
	mfctl		%CR11,%r1
// CHECK: 01 60 08 a2
	mfctl		%SAR,%r2
// CHECK: 0c 60 90 84
	ldw		0(%SR2,%r3),%r4
// CHECK: 01 65 18 40
	mtctl		%r5,%Sar

foo:	.reg %r5
// CHECK: 08 05 02 43
	copy		foo,%r3

.ifdef ERR
// ERR: :[[#@LINE+1]]:2: error: expected register operands
	copy		FOO,%r3
.endif
