// RUN: llvm-mc -triple=hppa-unknown-linux-gnu %s | FileCheck %s

// Every instruction the assembler accepts has to print, both for -S output and
// for llvm-objdump.  Several PA-RISC encodings are shared between mnemonics and
// are carried through the assembler with the sub-opcode as an operand; these
// are the forms that regressed when that operand had no printer.

// CHECK: stw,ma %r3,8(%r30)
	stw,ma %r3,8(%r30)
// CHECK: ldw,mb -8(%r30), %r3
	ldw,mb -8(%r30),%r3
// CHECK: stb,ma %r3,1(%r30)
	stb,ma %r3,1(%r30)
// CHECK: ldh,ma 2(%r30), %r3
	ldh,ma 2(%r30),%r3

// CHECK: cmpclr,< %r1, %r2, %r3
	comclr,< %r1,%r2,%r3
// CHECK: add,= %r1, %r2, %r3
	add,= %r1,%r2,%r3

// CHECK: depw,z %r4, 10, 8, %r5
	depw,z %r4,10,8,%r5
// CHECK: depwi 1, 20, 4, %r6
	depwi 1,20,4,%r6
// CHECK: extru,= %r7, 5, 3, %r8
	extru,= %r7,5,3,%r8

// CHECK: cmpiclr,>= 3, %r1, %r2
	cmpiclr,>= 3,%r1,%r2
// CHECK: subi,< 5, %r1, %r2
	subi,< 5,%r1,%r2

// CHECK: bb,< %r5, 3, .Ltgt
// CHECK: movb,= %r1, %r2, .Ltgt
// CHECK: cmpb,<> %r1, %r2, .Ltgt
	bb,< %r5,3,.Ltgt
	movb,= %r1,%r2,.Ltgt
	cmpb,<> %r1,%r2,.Ltgt
.Ltgt:
	nop

// CHECK: fdc %r1(%r2)
	fdc %r1(%r2)
// CHECK: pdtlb %r1(%sr0,%r2)
	pdtlb %r1(%sr0,%r2)
// CHECK: pdtlb,l,m %r1(%sr1,%r2)
	pdtlb,l,m %r1(%sr1,%r2)
// CHECK: pitlb,l,m %r1(%sr5,%r2)
	pitlb,l,m %r1(%sr5,%r2)
// CHECK: idtlba %r1, (%sr0,%r2)
	idtlba %r1,(%sr0,%r2)
// CHECK: prober (%sr0,%r2), %r3, %r4
	prober (%sr0,%r2),%r3,%r4
// CHECK: ldwx %r1(%r2), %r3
	ldwx %r1(%r2),%r3
// CHECK: lci %r1(%r2), %r3
	lci %r1(%r2),%r3
// CHECK: syncdma
	syncdma
// CHECK: shrpw %r1, %r2, %sar, %r3
	shrpw %r1,%r2,%sar,%r3
