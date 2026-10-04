// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -Ss - | FileCheck %s

// `.code` is GNU as's ELF spelling of `.text`: libgcrypt's udiv-qrnnd puts a
// constant in .data and goes back to its code with it.  The function, and its
// unwind entry, are in .text, as GNU as puts them.

	.data
	.word 0x43f00000
	.code
	.globl f
f:
	.proc
	.callinfo
	.entry
	bv %r0(%r2)
	nop
	.exit
	.procend

// CHECK: [ 2] .text             PROGBITS {{[0-9a-f]+}} {{[0-9a-f]+}} 000008
// CHECK: [ 3] .data             PROGBITS {{[0-9a-f]+}} {{[0-9a-f]+}} 000004
// CHECK: .PARISC.unwind    PROGBITS {{[0-9a-f]+}} {{[0-9a-f]+}} 000010
// CHECK: 00000000     8 FUNC    GLOBAL DEFAULT     2 f
