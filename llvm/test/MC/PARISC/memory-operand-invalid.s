// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefixes=CHECK --implicit-check-not=error:
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE --implicit-check-not=error:

// A memory operand where the instruction wants something else is an error,
// as it is for GNU as; these took the displacement and dropped the rest.

// An immediate is a number, not an address.
	ldil 8(%r3),%r4
// CHECK: [[@LINE-1]]:2: error: expected: ldil imm, rd
	addil 8(%sr1,%r3),%r1
// CHECK: [[@LINE-1]]:2: error: expected: addil imm, base
	ldi 8(%r3),%r4
// CHECK: [[@LINE-1]]:2: error: expected: ldi imm, rd
	addi 8(%r3),%r4,%r5
// CHECK: [[@LINE-1]]:2: error: expected: addi imm, rs, rd
	extrw,u %r3,31(%r5),2,%r4
// CHECK: [[@LINE-1]]:2: error: expected: extru/extrs rs, p, len, rd
	shrpw %r3,%r4,8(%r5),%r6
// CHECK: [[@LINE-1]]:2: error: expected: shrpw r1, r2, sa, t
	break 1(%r3),2
// CHECK: [[@LINE-1]]:2: error: expected: break im5, im13
	b,l 8(%r3),%r2
// CHECK: [[@LINE-1]]:2: error: expected: b,l target, %link
	bb,< %r3,5(%r4),.
// CHECK: [[@LINE-1]]:2: error: expected: bb,cond r, pos, target

// ldo computes an address and names no space.
	ldo 8(%sr0,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: ldo takes no space register
	ldo 8(%sr1,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: ldo takes no space register

// bv takes an index register, and no space register.  A plain number is the
// index register, as GNU as reads it, so only one past %r31 is refused.
	bv 32(%r3)
// CHECK: [[@LINE-1]]:2: error: bv takes an index register, not a displacement
	bv,n sym(%r3)
// CHECK: [[@LINE-1]]:2: error: bv takes an index register, not a displacement
	bv %r5(%sr0,%r3)
// CHECK: [[@LINE-1]]:2: error: expected: bv x(b)
	bv,n %r0(%sr1,%r3)
// CHECK: [[@LINE-1]]:2: error: expected: bv,n x(b)

// Wide mode spends the long form's space-register bits on the displacement,
// so it names only the base's space.  GNU as accepts ldw and the other word
// forms here and ORs the space into the displacement: its own objdump reads
// ldw 0x100(%sr1,%r3) back as ldw 0x2100(%r3).  It rejects the doubleword ones.
// The short forms keep their space field.
	ldw 8(%sr1,%r3),%r4
	stw %r4,-16(%sr3,%r3)
	ldw 0x100(%sr0,%r3),%r4
	ldw 0x100(%sr1,%r3),%r4
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	stb %r5,-100(%sr3,%r3)
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	ldwm 8(%sr1,%r2),%r3
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	stwm %r5,-64(%sr3,%r30)
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	ldw,ma 0x100(%sr1,%r3),%r4
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	ldd 0x100(%sr1,%r3),%r4
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	fldw 0x100(%sr1,%r3),%fr4
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	fstd %fr4,0x100(%sr2,%r3)
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode

// The quad stores have only a five-bit displacement and take a whole
// register; there are no quad loads.
	fstqs %fr4,16(%r3)
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]
	fstqs %fr4R,5(%r3)
// CHECK: [[@LINE-1]]:2: error: expected an FP register
	fstqx %fr4,32(%r3)
// CHECK: [[@LINE-1]]:2: error: expected: register-indexed address x(base)
	fldqs 5(%r3),%fr4
// CHECK: [[@LINE-1]]:2: error: unrecognized instruction: fldqs
