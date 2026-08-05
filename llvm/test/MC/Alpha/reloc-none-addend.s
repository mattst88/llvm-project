# RUN: llvm-mc -triple=alpha-unknown-linux-gnu -filetype=obj %s \
# RUN:   | llvm-readobj -r - | FileCheck %s

## The tags that pair a !lituse with its !literal are dropped from the object
## file; a R_ALPHA_NONE that the source asked for is not.
# CHECK:      0x0 R_ALPHA_LITERAL x 0x0
# CHECK-NEXT: 0x4 R_ALPHA_LITUSE - 0x1
# CHECK-NEXT: 0x0 R_ALPHA_NONE - 0x5
# CHECK-NEXT: }
	.reloc	., R_ALPHA_NONE, 5
	ldq	$1, x($29)	!literal!1
	ldq	$1, 0($1)	!lituse_base!1
