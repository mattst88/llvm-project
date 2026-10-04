// RUN: llvm-mc -triple=hppa2.0-unknown-linux-gnu -filetype=obj %s -o %t
// RUN: llvm-readelf -r -x .llvm.call-graph-profile %t | FileCheck %s

// The call graph profile that -fprofile-use writes: one entry of
// (from, to, count) per edge, with an R_PARISC_NONE for each end.

// CHECK:      Relocation section '.rel.llvm.call-graph-profile'
// CHECK-NEXT: Offset
// CHECK-NEXT: {{0+}}0 {{.*}} R_PARISC_NONE {{[0-9a-f]+}} a
// CHECK-NEXT: {{0+}}0 {{.*}} R_PARISC_NONE {{[0-9a-f]+}} b
// CHECK-NEXT: {{0+}}8 {{.*}} R_PARISC_NONE {{[0-9a-f]+}} b
// CHECK-NEXT: {{0+}}8 {{.*}} R_PARISC_NONE {{[0-9a-f]+}} c
// CHECK:      Hex dump of section '.llvm.call-graph-profile':
// CHECK-NEXT: 0x00000000 00000000 00000020 00000000 00000005

	.text
	.globl a
a:	nop
b:	nop
	.globl c
c:	nop

	.cg_profile a, b, 32
	.cg_profile b, c, 5
