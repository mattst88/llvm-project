// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// Without '%', a register's name is a symbol unless .reg made it a register,
// as in GNU as: these labels are branch targets and expressions, not %r30,
// %r29, %r26, %r5, %sr2 and %cr11.

sp:
// CHECK: b,n sp
// CHECK-NEXT: fixup A - offset: 0, value: sp,
	b,n sp
	nop
ap:
// CHECK: bl ap, %r2
// CHECK-NEXT: fixup A - offset: 0, value: ap,
	bl ap,%r2
	nop
arg0:
// CHECK: ldil L%arg0, %r1
	ldil L%arg0,%r1
// CHECK: ldo R%arg0(%r1), %r1
	ldo R%arg0(%r1),%r1
r5:
sr2:
cr11:
// CHECK: .long r5
// CHECK: .long sr2
// CHECK: .long cr11
	.word r5, sr2, cr11

// A parenthesis opening with such a name is an expression, not an address.
// CHECK: ldo ap-sp(%r1), %r1
	ldo (ap - sp)(%r1),%r1

// `name = x` assigns a symbol when x is one.
// CHECK: x = sp
x = sp
// CHECK: .long x
	.word x

.ifdef ERR
// ERR: :[[@LINE+1]]:2: error: expected register operands
	copy dp,%r5
// ERR: :[[@LINE+1]]:8: error: expected base register after '('
	ldw 0(sp),%r5
// ERR: :[[@LINE+1]]:8: error: expected base register after '('
	ldw 0(sr2,%r3),%r4
// ERR: :[[@LINE+1]]:2: error: mtsp space register must be a constant
	mtsp %r1,sr3
// ERR: :[[@LINE+1]]:2: error: mtctl control register must be a constant
	mtctl %r1,sar
.endif
