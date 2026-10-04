// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck --check-prefix=ERR %s

// The ALU operations name their condition field by what they compute.  Every
// encoding here is GNU as's.

// An add tests its carry and signed overflow, so its conditions 4 and 5 and
// their negations are nuv, znv, uv and vnz where a compare has << and <<=.
// shladd, addi and the add trap forms name them the same way.
// CHECK: add,nuv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x86,0x06]
	add,nuv %r4,%r5,%r6
// CHECK: add,znv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xa6,0x06]
	add,znv %r4,%r5,%r6
// CHECK: add,uv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x96,0x06]
	add,uv %r4,%r5,%r6
// CHECK: add,vnz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xb6,0x06]
	add,vnz %r4,%r5,%r6
// CHECK: addc,nuv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x87,0x06]
	addc,nuv %r4,%r5,%r6
// CHECK: add,l,znv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xaa,0x06]
	add,l,znv %r4,%r5,%r6
// CHECK: add,tsv,uv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x9e,0x06]
	add,tsv,uv %r4,%r5,%r6
// CHECK: add,c,tsv,vnz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xbf,0x06]
	add,c,tsv,vnz %r4,%r5,%r6
// CHECK: sh1add,nuv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x86,0x46]
	sh1add,nuv %r4,%r5,%r6
// CHECK: sh2addl,vnz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xba,0x86]
	sh2addl,vnz %r4,%r5,%r6
// CHECK: sh3addo,uv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x9e,0xc6]
	sh3addo,uv %r4,%r5,%r6
// CHECK: addi,znv 12, %r5, %r6 ; encoding: [0xb4,0xa6,0xa0,0x18]
	addi,znv 12,%r5,%r6
// CHECK: addi,tc,uv 12, %r5, %r6 ; encoding: [0xb0,0xa6,0x90,0x18]
	addi,tc,uv 12,%r5,%r6
// CHECK: addi,tsv,vnz 12, %r5, %r6 ; encoding: [0xb4,0xa6,0xb8,0x18]
	addi,tsv,vnz 12,%r5,%r6

// A compare keeps <<, <<= and the rest.
// CHECK: sub,<< %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x84,0x06]
	sub,<< %r4,%r5,%r6
// CHECK: sub,>>= %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x94,0x06]
	sub,>>= %r4,%r5,%r6
// CHECK: subi,<<= 12, %r5, %r6 ; encoding: [0x94,0xa6,0xa0,0x18]
	subi,<<= 12,%r5,%r6

// A logical operation has only =, <, <=, od and their negations.
// CHECK: and,od %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xe2,0x06]
	and,od %r4,%r5,%r6
// CHECK: or,ev %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xf2,0x46]
	or,ev %r4,%r5,%r6

// A unit operation tests the bytes, halfwords and digits of its result.
// CHECK: uaddcm,swz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x29,0x86]
	uaddcm,swz %r4,%r5,%r6
// CHECK: uaddcm,sbz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x49,0x86]
	uaddcm,sbz %r4,%r5,%r6
// CHECK: uaddcm,shz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x69,0x86]
	uaddcm,shz %r4,%r5,%r6
// CHECK: uaddcm,sdc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x89,0x86]
	uaddcm,sdc %r4,%r5,%r6
// CHECK: uaddcm,swc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xa9,0x86]
	uaddcm,swc %r4,%r5,%r6
// CHECK: uaddcm,sbc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xc9,0x86]
	uaddcm,sbc %r4,%r5,%r6
// CHECK: uaddcm,shc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xe9,0x86]
	uaddcm,shc %r4,%r5,%r6
// CHECK: uaddcm,tr %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x19,0x86]
	uaddcm,tr %r4,%r5,%r6
// CHECK: uaddcm,nwz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x39,0x86]
	uaddcm,nwz %r4,%r5,%r6
// CHECK: uaddcm,nbz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x59,0x86]
	uaddcm,nbz %r4,%r5,%r6
// CHECK: uaddcm,nhz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x79,0x86]
	uaddcm,nhz %r4,%r5,%r6
// CHECK: uaddcm,ndc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x99,0x86]
	uaddcm,ndc %r4,%r5,%r6
// CHECK: uaddcm,nwc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xb9,0x86]
	uaddcm,nwc %r4,%r5,%r6
// CHECK: uaddcm,nbc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xd9,0x86]
	uaddcm,nbc %r4,%r5,%r6
// CHECK: uaddcm,nhc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xf9,0x86]
	uaddcm,nhc %r4,%r5,%r6
// CHECK: uaddcm,tc,sbz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x49,0xc6]
	uaddcm,tc,sbz %r4,%r5,%r6

// The doubleword forms put the star before the name.  The carry and borrow of a
// doubleword are dc and db; GNU as takes addc and subb only with word
// conditions.
// CHECK: add,*nuv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x86,0x26]
	add,*nuv %r4,%r5,%r6
// CHECK: add,*vnz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xb6,0x26]
	add,*vnz %r4,%r5,%r6
// CHECK: add,dc,* %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x07,0x26]
	add,dc %r4,%r5,%r6
// CHECK: add,dc,*znv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xa7,0x26]
	add,dc,*znv %r4,%r5,%r6
// CHECK: sub,db,* %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x05,0x26]
	sub,db %r4,%r5,%r6
// CHECK: sub,db,*<< %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x85,0x26]
	sub,db,*<< %r4,%r5,%r6
// CHECK: add,dc,tsv,*uv %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x9f,0x26]
	add,dc,tsv,*uv %r4,%r5,%r6
// CHECK: uaddcm,*sbz %r4, %r5, %r6 ; encoding: [0x08,0xa4,0x49,0xa6]
	uaddcm,*sbz %r4,%r5,%r6
// CHECK: uaddcm,tc,*nhc %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xf9,0xe6]
	uaddcm,tc,*nhc %r4,%r5,%r6
// CHECK: and,*od %r4, %r5, %r6 ; encoding: [0x08,0xa4,0xe2,0x26]
	and,*od %r4,%r5,%r6
// shladd sets the same bit; GNU as takes a doubleword condition only on the
// shladd spelling.
// CHECK: shladd,* %r4, 2, %r5, %r6 ; encoding: [0x08,0xa4,0x06,0xa6]
	shladd,* %r4,2,%r5,%r6
// CHECK: shladd,*= %r4, 2, %r5, %r6 ; encoding: [0x08,0xa4,0x26,0xa6]
	shladd,*= %r4,2,%r5,%r6
// CHECK: shladd,l,*= %r4, 3, %r5, %r6 ; encoding: [0x08,0xa4,0x2a,0xe6]
	shladd,l,*= %r4,3,%r5,%r6
// CHECK: shladd,tsv,*< %r4, 3, %r5, %r6 ; encoding: [0x08,0xa4,0x4e,0xe6]
	shladd,tsv,*< %r4,3,%r5,%r6

// cmpiclr's doubleword bit is bit 11, which the encoder used to leave clear.
// addi and subi keep bit 11 for ,tsv, so GNU as takes no ,* on them.
// CHECK: cmpiclr,*<> 3, %r7, %r0 ; encoding: [0x90,0xe0,0x38,0x06]
	cmpiclr,*<> 3,%r7,%r0
// CHECK: cmpiclr,*= -1024, %r7, %r1 ; encoding: [0x90,0xe1,0x28,0x01]
	cmpiclr,*= -1024,%r7,%r1
// CHECK: cmpiclr,<> 3, %r7, %r0 ; encoding: [0x90,0xe0,0x30,0x06]
	cmpiclr,<> 3,%r7,%r0

.ifdef ERR
// ERR: :[[@LINE+1]]:1: error: addi has no doubleword conditions
addi,*<> 3,%r7,%r1
// ERR: :[[@LINE+1]]:1: error: addi has no doubleword conditions
addi,tc,*= 3,%r7,%r1
// ERR: :[[@LINE+1]]:1: error: subi has no doubleword conditions
subi,*<> 3,%r7,%r1
.endif
