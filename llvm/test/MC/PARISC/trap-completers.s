// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s

// The trap completers, and the PA 1.1 mnemonics that spell them.  Every
// encoding here is GNU as's.

// The trap completers of the register operations.  ,tsv traps on signed
// overflow and ,tc on the condition; they go with add's ,c and sub's ,b in
// either order, and a condition follows them.
// CHECK: add,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0e,0x06]
	add,tsv %r4,%r5,%r6
// CHECK: add,tsv,<> %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x3e,0x06]
	add,tsv,<> %r4,%r5,%r6
// CHECK: add,c,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0f,0x06]
	add,c,tsv %r4,%r5,%r6
// CHECK: add,c,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0f,0x06]
	add,tsv,c %r4,%r5,%r6
// CHECK: sub,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0c,0x06]
	sub,tsv %r4,%r5,%r6
// CHECK: sub,tc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x04,0xc6]
	sub,tc %r4,%r5,%r6
// CHECK: sub,tc,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0c,0xc6]
	sub,tc,tsv %r4,%r5,%r6
// CHECK: sub,tc,tsv,< %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x4c,0xc6]
	sub,tsv,tc,< %r4,%r5,%r6
// CHECK: sub,b,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0d,0x06]
	sub,b,tsv %r4,%r5,%r6
// CHECK: uaddcm,tc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x09,0xc6]
	uaddcm,tc %r4,%r5,%r6

// A condition after the carry or ,l, which no trap completer separates.
// CHECK: addc,= %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x27,0x06]
	add,c,= %r4,%r5,%r6
// CHECK: add,l,= %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x2a,0x06]
	add,l,= %r4,%r5,%r6

// The shift-and-add forms: ,l has no carry out and ,tsv traps.
// CHECK: sh2addl %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0a,0x86]
	shladd,l %r4,2,%r5,%r6
// CHECK: sh3addo %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0e,0xc6]
	shladd,tsv %r4,3,%r5,%r6
// CHECK: sh3addo,< %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x4e,0xc6]
	shladd,tsv,< %r4,3,%r5,%r6

// The immediate forms.  addi,tc is opcode 0x2c; ,tsv is bit 11.
// CHECK: addi,tc 5, %r5, %r6 ; encoding: [0xb0,0xa6,0x00,0x0a]
	addi,tc 5,%r5,%r6
// CHECK: addi,tc,tsv 5, %r5, %r6 ; encoding: [0xb0,0xa6,0x08,0x0a]
	addi,tc,tsv 5,%r5,%r6
// CHECK: addi,tsv 5, %r5, %r6 ; encoding: [0xb4,0xa6,0x08,0x0a]
	addi,tsv 5,%r5,%r6
// CHECK: addi,tsv,< 5, %r5, %r6 ; encoding: [0xb4,0xa6,0x48,0x0a]
	addi,tsv,< 5,%r5,%r6
// CHECK: addi,tc,tsv,<> 5, %r5, %r6 ; encoding: [0xb0,0xa6,0x38,0x0a]
	addi,tc,tsv,<> 5,%r5,%r6
// CHECK: subi,tsv 5, %r5, %r6 ; encoding: [0x94,0xa6,0x08,0x0a]
	subi,tsv 5,%r5,%r6
// CHECK: subi,tsv,<> 5, %r5, %r6 ; encoding: [0x94,0xa6,0x38,0x0a]
	subi,tsv,<> 5,%r5,%r6

// The PA 1.1 mnemonics for the same operations.
// CHECK: add,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0e,0x06]
	addo %r4,%r5,%r6
// CHECK: add,c,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0f,0x06]
	addco %r4,%r5,%r6
// CHECK: sub,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0c,0x06]
	subo %r4,%r5,%r6
// CHECK: sub,b,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0d,0x06]
	subbo %r4,%r5,%r6
// CHECK: sub,tc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x04,0xc6]
	subt %r4,%r5,%r6
// CHECK: sub,tc,tsv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0c,0xc6]
	subto %r4,%r5,%r6
// CHECK: uaddcm,tc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x09,0xc6]
	uaddcmt %r4,%r5,%r6
// CHECK: sh1addl %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0a,0x46]
	sh1addl %r4,%r5,%r6
// CHECK: sh2addo %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0e,0x86]
	sh2addo %r4,%r5,%r6
// CHECK: sh3addo,= %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x2e,0xc6]
	sh3addo,= %r4,%r5,%r6
// CHECK: addi,tsv 5, %r5, %r6 ; encoding: [0xb4,0xa6,0x08,0x0a]
	addio 5,%r5,%r6
// CHECK: addi,tc 5, %r5, %r6 ; encoding: [0xb0,0xa6,0x00,0x0a]
	addit 5,%r5,%r6
// CHECK: subi,tsv 5, %r5, %r6 ; encoding: [0x94,0xa6,0x08,0x0a]
	subio 5,%r5,%r6

// Over a doubleword, the carry and borrow are spelled dc and db.
// CHECK: add,dc,tsv,* %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0f,0x26]
	add,dc,tsv %r4,%r5,%r6
// CHECK: sub,db,tsv,* %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x0d,0x26]
	sub,db,tsv %r4,%r5,%r6
// CHECK: sub,db,tsv,*<> %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x3d,0x26]
	sub,db,tsv,*<> %r4,%r5,%r6
