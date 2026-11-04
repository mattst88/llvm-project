# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %s -o %t
# RUN: llvm-readelf -r -x .llvm.call-graph-profile %t | FileCheck %s

## The call graph profile that -fprofile-use writes: one (from, to, count)
## entry per edge, with an R_ALPHA_NONE for each end.  The ELF streamer emits
## those as .reloc directives of BFD_RELOC_NONE.

# CHECK:      Relocation section '.rel.llvm.call-graph-profile'
# CHECK-NEXT: Offset
# CHECK-NEXT: {{0+}}0 {{.*}} R_ALPHA_NONE {{[0-9a-f]+}} a
# CHECK-NEXT: {{0+}}0 {{.*}} R_ALPHA_NONE {{[0-9a-f]+}} b
# CHECK-NEXT: {{0+}}8 {{.*}} R_ALPHA_NONE {{[0-9a-f]+}} b
# CHECK-NEXT: {{0+}}8 {{.*}} R_ALPHA_NONE {{[0-9a-f]+}} c
# CHECK:      Hex dump of section '.llvm.call-graph-profile':
# CHECK-NEXT: 0x00000000 20000000 00000000 05000000 00000000

	.text
	.globl a
a:	ret
b:	ret
	.globl c
c:	ret

	.cg_profile a, b, 32
	.cg_profile b, c, 5
