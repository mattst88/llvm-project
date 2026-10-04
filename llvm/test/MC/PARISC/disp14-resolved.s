// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o %t.o
// RUN: llvm-objdump -dr %t.o | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o %t64.o
// RUN: llvm-objdump -dr %t64.o | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj --defsym=WIDE=1 %s -o %t64w.o
// RUN: llvm-objdump -dr %t64w.o | FileCheck --check-prefixes=CHECK,WIDE %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj --defsym=ERR=1 %s -o /dev/null 2>&1 | \
// RUN:   FileCheck --check-prefix=ERR %s
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj --defsym=ERR=1 %s -o /dev/null 2>&1 | \
// RUN:   FileCheck --check-prefix=ERR %s

// A displacement the assembler resolves at layout is the whole value, not
// its eleven low bits, and goes in the opcode's format: fldd keeps the bit
// that tells it from ldd.  The words are GNU as's.

	.level 2.0
a:
// CHECK: 34 22 12 40 {{.*}}ldo 2336(%r1), %r2
	ldo b-a(%r1),%r2
// CHECK: 48 22 32 40 {{.*}}ldw 6432(%r1), %r2
	ldw c-a(%r1),%r2
// CHECK: 50 24 32 42 {{.*}}fldd 6432(%r1), %fr4
	fldd c-a(%r1),%fr4
// CHECK: 5c 24 32 40 {{.*}}fldw 6432(%r1), %fr4L
	fldw c-a(%r1),%fr4
// CHECK: 34 23 3f df {{.*}}ldo -17(%r1), %r3
	ldo a-b+0x90f(%r1),%r3
// R% of a resolved value is still its low eleven bits.
// CHECK: 50 24 02 42 {{.*}}fldd 288(%r1), %fr4
	fldd R%c-a(%r1),%fr4

// An undefined symbol is left to the linker, as R_PARISC_DIR14F.
// CHECK: 48 02 00 00 {{.*}}ldw 0(%r0), %r2
// CHECK-NEXT: R_PARISC_DIR14F ext+0x10{{$}}
	ldw ext+16(%r0),%r2

	.p2align 4
	.space 0x900
b:	.space 0x1000
c:	.space 0x10

.ifdef WIDE
// In the wide ABI the loads, the stores and ldo reach sixteen bits.
w:
// WIDE: 34 03 60 18 {{.*}}ldo 12300(%r0), %r3
	ldo far-w(%r0),%r3
// WIDE: 50 04 60 22 {{.*}}fldd 12304(%r0), %fr4
	fldd far2-w(%r0),%fr4
	.space 0x3004
far:	.word 0
far2:	.dword 0
.endif

.ifdef ERR
e:
// ERR-DAG: :[[#@LINE+1]]:{{[0-9]+}}: error: displacement out of range [{{-8192, 8191|-32768, 32767}}]
	ldw d-e(%r1),%r2
// ERR-DAG: :[[#@LINE+1]]:{{[0-9]+}}: error: displacement out of range [{{-8192, 8191|-32768, 32767}}]
	ldw e-d(%r1),%r2
// ERR-DAG: :[[#@LINE+1]]:{{[0-9]+}}: error: displacement must be a multiple of 8
	fldd c-a+4(%r1),%fr4
// ERR-DAG: :[[#@LINE+1]]:{{[0-9]+}}: error: displacement must be a multiple of 4
	fldw c-a+2(%r1),%fr4
	.space 0x8000
d:	.word 0
.endif
