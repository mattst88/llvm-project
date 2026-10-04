// RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t.o
// RUN: llvm-objdump -d %t.o | FileCheck %s
// RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o - | \
// RUN:   llvm-readelf -x .text - | FileCheck --check-prefix=DATA %s

// The wide ABI's hand-written assembly, none of which the assembler could read
// before: the 64-bit kernel is built with GNU as for exactly this reason.
// Every encoding here matches hppa64-unknown-linux-gnu-as for the same source.

	.level 2.0w
	.text
// Doubleword load and store.  A displacement that fits five bits takes the
// short form, as GNU as writes it; anything wider takes the long one.
	ldd 0(%r30), %r31
	ldd 8(%r30), %r31
	ldd -16(%r3), %r4
	std %r31, 0(%r30)
	ldd 256(%r3), %r4
	std %r4, 256(%r3)
// With base modify, and indexed with a shift.
	std,ma %r5, 0(%r8)
	ldd,mb -8(%r8), %r5
	ldd,s %r20(%r19), %r19
// The doubleword conditions: the star can stand alone or carry a condition.
	andcm,* %r26, %r21, %r26
	and,*= %r1, %r19, %r0
	or,*tr %r23, %r0, %r24
	add,*>= %r3, %r4, %r5
// The wide indirect branch.
	bve (%r2)
	bve,n (%r5)
// And the instruction address, which wide-mode code reads to find itself.
	mfia %r2
// A base-modify load or store whose displacement will not fit five bits keeps
// its opcode and says "modify" in the displacement field, which is free to
// because the displacement is doubleword aligned.
	std,ma %r3, 144(%r30)
	ldd,mb -144(%r30), %r3
// The doubleword compare and add immediate branches.
	cmpib,*>>=,n 15, %r24, .
	addib,*= -1, %r23, .

// CHECK-LABEL: <.text>:
// CHECK-NEXT: 0f c0 10 df {{.*}}ldd 0(%r30), %r31
// CHECK-NEXT: 0f d0 10 df {{.*}}ldd 8(%r30), %r31
// CHECK-NEXT: 0c 61 10 c4 {{.*}}ldd -16(%r3), %r4
// CHECK-NEXT: 0f df 12 c0 {{.*}}std %r31, 0(%r30)
// CHECK-NEXT: 50 64 02 00 {{.*}}ldd 256(%r3), %r4
// CHECK-NEXT: 70 64 02 00 {{.*}}std %r4, 256(%r3)
// CHECK-NEXT: 0d 05 12 e0
// CHECK-NEXT: 0d 11 30 e5
// CHECK-NEXT: 0e 74 20 d3 {{.*}}ldd,s %r20(%r19), %r19
// CHECK-NEXT: 0a ba 00 3a
// CHECK-NEXT: 0a 61 22 20
// CHECK-NEXT: 08 17 12 78
// CHECK-NEXT: 08 83 56 25
// CHECK-NEXT: e8 40 d0 00 {{.*}}bve (%r2)
// CHECK-NEXT: e8 a0 d0 02 {{.*}}bve,n (%r5)
// CHECK-NEXT: 00 00 14 a2 {{.*}}mfia %r2
// CHECK-NEXT: 73 c3 01 28
// CHECK-NEXT: 53 c3 3e ed
// CHECK-NEXT: ef 1e 9f f7
// CHECK-NEXT: a6 ff bf f5

// DATA: 0fc010df 0fd010df 0c6110c4 0fdf12c0
