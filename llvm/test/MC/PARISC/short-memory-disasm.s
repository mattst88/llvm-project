// RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
// RUN: llvm-objdump -d %t.o | FileCheck %s

// The short-displacement and register-indexed load/store forms carry their
// mnemonic in an operand, so they are code-generation only and TableGen leaves
// them out of the decoder tables.  They are what GNU as writes wherever a
// space register is named, and what an import stub is made of, so the
// disassembler decodes them by hand.  Every encoding below matches what
// hppa2.0-unknown-linux-gnu-as produces for the same source.

	.text
	ldw 0(%sr0,%r22), %r21
	ldw 4(%sr0,%r22), %r19
	ldw -8(%sr0,%r3), %r4
	ldh 2(%sr0,%r5), %r6
	ldb 1(%sr0,%r7), %r8
	stw %r21, 0(%sr0,%r22)
	sth %r6, 2(%sr0,%r5)
	stb %r8, -1(%sr0,%r7)
	ldwx %r4(%sr0,%r5), %r6
	ldhx %r7(%sr0,%r8), %r9
	ldbx %r10(%sr0,%r11), %r12
	ldwx,s %r4(%sr0,%r5), %r6
	ldcw 0(%sr0,%r22), %r21

// The displacement is stored with its sign in bit 0, so the field of the
// second load reads 8 and the displacement is 4.
// CHECK:      0e c0 10 95 {{.*}}ldw 0(%r22), %r21
// CHECK-NEXT: 0e c8 10 93 {{.*}}ldw 4(%r22), %r19
// CHECK-NEXT: 0c 71 10 84 {{.*}}ldw -8(%r3), %r4
// CHECK-NEXT: 0c a4 10 46 {{.*}}ldh 2(%r5), %r6
// CHECK-NEXT: 0c e2 10 08 {{.*}}ldb 1(%r7), %r8
// CHECK-NEXT: 0e d5 12 80 {{.*}}stw %r21, 0(%r22)
// CHECK-NEXT: 0c a6 12 44 {{.*}}sth %r6, 2(%r5)
// CHECK-NEXT: 0c e8 12 1f {{.*}}stb %r8, -1(%r7)
// CHECK-NEXT: 0c a4 00 86 {{.*}}ldwx %r4(%r5), %r6
// CHECK-NEXT: 0d 07 00 49 {{.*}}ldhx %r7(%r8), %r9
// CHECK-NEXT: 0d 6a 00 0c {{.*}}ldbx %r10(%r11), %r12
// CHECK-NEXT: 0c a4 20 86 {{.*}}ldwx,s %r4(%r5), %r6
// CHECK-NEXT: 0e c0 11 d5 {{.*}}ldcw 0(%r22), %r21
