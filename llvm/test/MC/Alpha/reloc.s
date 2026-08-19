# RUN: llvm-mc -triple=alpha-unknown-linux-gnu -filetype=obj %s \
# RUN:   | llvm-readobj -r - | FileCheck %s

# CHECK: R_ALPHA_GPDISP
# CHECK: R_ALPHA_LITERAL g
# CHECK: R_ALPHA_GPRELHIGH g
# CHECK: R_ALPHA_GPRELLOW g
# CHECK: R_ALPHA_GPREL16 g

# The object path is not the only one these expressions reach: printing one
# needs a printSpecifierExpr of its own, and without it the base class's
# unreachable is hit instead of the suffix being written back out.
	ldgp $29, 0($27)
	ldq $27, g($29)		!literal
	jsr $26, ($27)
	ldah $0, g($29)		!gprelhigh
	lda $0, g($0)		!gprellow
# The 16-bit gp-relative form, which GNU as spells !gprel.
	lda $0, g($29)		!gprel
	ret
