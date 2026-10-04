// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --implicit-check-not=error:

// Register names in the diagnostics carry a single '%'.
// CHECK: :[[@LINE+1]]:2: error: expected: mtsp rs, %srN
	mtsp 3,%r4
// CHECK: :[[@LINE+1]]:2: error: expected: mfctl %crN, rd
	mfctl %r4,%r5

// An FP load or store takes an FP register, of either width, as GNU as does.
// CHECK: :[[@LINE+1]]:2: error: expected an FP register
	fldw 8(%r3),%r4
// CHECK: :[[@LINE+1]]:2: error: expected an FP register
	fstd %r4,8(%r3)
// CHECK: :[[@LINE+1]]:2: error: expected an FP register
	fldd,ma 8(%r3),%r7
// CHECK: :[[@LINE+1]]:2: error: expected an FP register
	fstw,mb %r7,-4(%r3)

// The trap completers go with the carry and borrow but not with ,l, and ,tc
// goes with neither.  GNU as refuses these too.
// CHECK: :[[@LINE+1]]:2: error: conflicting completers
	add,l,tsv %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:2: error: conflicting completers
	sub,b,tc %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:2: error: conflicting completers
	add,c,dc %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:2: error: conflicting completers
	shladd,l,tsv %r4,1,%r5,%r6

// Each class of ALU operation has its own condition names.  GNU as refuses
// these too.
// CHECK: :[[@LINE+1]]:6: error: invalid condition '<<'
	add,<< %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:10: error: invalid condition '>>='
	add,tsv,>>= %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:7: error: invalid condition '<<='
	addi,<<= 1,%r5,%r6
// CHECK: :[[@LINE+1]]:6: error: invalid condition 'nuv'
	sub,nuv %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:6: error: invalid condition 'sv'
	and,sv %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:9: error: invalid condition '<'
	uaddcm,< %r4,%r5,%r6
// CHECK: :[[@LINE+1]]:7: error: invalid condition '<<'
	add,*<< %r4,%r5,%r6

// A numeric branch target is a byte displacement, so it must be a whole
// number of words and fit the form's field, as GNU as requires.
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be a multiple of 4
	comb,= %r1,%r2,6
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-8192, 8188]
	comb,= %r1,%r2,8192
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-8192, 8188]
	cmpib,= 1,%r4,-8196
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-8192, 8188]
	bb,< %r3,5,8192
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-262144, 262140]
	b 262144
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-262144, 262140]
	bl -262148,%r2
// Before .level 2.0, b,l to %r2 is the 17-bit form, as GNU as writes it.
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-262144, 262140]
	b,l 262144,%r2
	.level 2.0
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-8388608, 8388604]
	b,l 8388608,%r2
	.level 1.1
// A control or space register is not a number.
// CHECK: :[[@LINE+1]]:2: error: expected: ldi imm, rd
	ldi %sar,%r4
// CHECK: :[[@LINE+1]]:2: error: expected: addi imm, rs, rd
	addi %sr3,%r4,%r5
// CHECK: :[[@LINE+1]]:2: error: expected: extru/extrs rs, p, len, rd
	extrw,u %r4,%cr8,5,%r6
// CHECK: :[[@LINE+1]]:2: error: expected: zvdep r, len, t
	zvdep %r4,%sar,10,%r6
// CHECK: :[[@LINE+1]]:2: error: immediate must be an integer in the range [0, 31]
	shrpw %r4,%r5,32,%r6
// CHECK: :[[@LINE+1]]:2: error: expected: shd r1, r2, sa, t
	shd %r4,%r5,%sar,%r6
// be,l names its link registers, which are fixed, and ble has no form
// without a space register.
// CHECK: :[[@LINE+1]]:2: error: expected: be,l off(%srN,base), %sr0, %r31
	be,l 0(%sr4,%r1),%sr0,%r2
// CHECK: :[[@LINE+1]]:2: error: expected: be,l off(%srN,base), %sr0, %r31
	be,l 0(%sr4,%r1),%sr1,%r31
// CHECK: :[[@LINE+1]]:2: error: expected: be,l off(%srN,base), %sr0, %r31
	be,l 0(%sr4,%r1)
// CHECK: :[[@LINE+1]]:2: error: expected: off(%srN,base)
	ble 8(%r3)
// CHECK: :[[@LINE+1]]:2: error: expected: off(%srN,base)
	ble,n 0(%sr4,%r1),%sr0,%r31
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be a multiple of 4
	be,l,n 2(%sr4,%r1),%sr0,%r31
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-262144, 262140]
	be 262144(%sr4,%r1)
// CHECK: :[[@LINE+1]]:2: error: branch displacement must be in the range [-262144, 262140]
	ble -262148(%sr4,%r1)
// CHECK: :[[@LINE+1]]:2: error: a branch displacement takes only R% or no selector
	be L%sym(%sr4,%r1)

// No relocation reaches a five- or eleven-bit immediate or a bit position or
// length.  (GNU as gives the eleven-bit ones R_PARISC_NONE and a zero.)
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	comiclr,= sym,%r1,%r2
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	subi sym,%r1,%r2
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	fldws sym(%r1),%fr4
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	fstds %fr4,sym(%r1)
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	ldws sym(%r1),%r2
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	stws %r2,sym(%r1)
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	extrw,u %r1,sym,4,%r2
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	depwi 1,31,sym,%r2
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	extrd,u %r1,sym,4,%r2
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	depd %r1,63,sym,%r2
// CHECK: :[[@LINE+1]]:2: error: this field takes only a constant
	movib,= sym,%r1,.

// spop0-3 and copr take a unit of 0-7, an operation that fits the form's
// field, and the registers the form names.
// CHECK: :[[@LINE+1]]:2: error: unit must be in the range [0, 7]
	spop0,8,5
// CHECK: :[[@LINE+1]]:2: error: operation must be in the range [0, 1048575]
	spop0,4,0x100000
// CHECK: :[[@LINE+1]]:2: error: operation must be in the range [0, 1023]
	spop3,4,1024 %r3,%r4
// CHECK: :[[@LINE+1]]:2: error: operation must be in the range [0, 4194303]
	copr,4,0x400000
// CHECK: :[[@LINE+1]]:2: error: expected: spop1,sfu,sop[,n] t
	spop1,4,5
// CHECK: :[[@LINE+1]]:2: error: expected: spop3,sfu,sop[,n] x, b
	spop3,4,5 %r3
// CHECK: :[[@LINE+1]]:2: error: expected: copr,uid,sop[,n]
	copr,4,5,m
// CHECK: :[[@LINE+1]]:2: error: expected: copr,uid,sop[,n]
	copr,4
// CHECK: :[[@LINE+1]]:2: error: expected: spop0,sfu,sop[,n]
	spop0,4,5 %r3
