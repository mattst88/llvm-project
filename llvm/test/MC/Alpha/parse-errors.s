# RUN: not llvm-mc -triple=alpha-unknown-linux-gnu %s -o /dev/null 2>&1 \
# RUN:   | FileCheck %s --implicit-check-not=error:

## What the parser says about a malformed directive, operand or qualifier.

	.ent
# CHECK: [[#@LINE-1]]:6: error: expected symbol name after .ent

	ldq $1, 0(5)
# CHECK: [[#@LINE-1]]:12: error: expected base register

	ldgp 0($27), 0($27)
# CHECK: [[#@LINE-1]]:7: error: expected register operand

	addq/su $1, $2, $3
# CHECK: [[#@LINE-1]]:2: error: instruction does not take a floating-point qualifier
