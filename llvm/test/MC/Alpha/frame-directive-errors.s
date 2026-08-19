# RUN: not llvm-mc -triple=alpha-unknown-linux-gnu -filetype=obj %s \
# RUN:   -o /dev/null 2>&1 | FileCheck %s

## An operand that is not an expression is an error.
	.ent	f
f:
	.frame	$30, 99999999999999999999, $26, 0
# CHECK: [[#@LINE-1]]:14: error:
	.mask	99999999999999999999, 0
# CHECK: [[#@LINE-1]]:8: error:
	.fmask	0, 99999999999999999999
# CHECK: [[#@LINE-1]]:12: error:
## One that is missing is only a warning.
	.mask	0
# CHECK: [[#@LINE-1]]:2: warning: bad .mask directive
	.end	f
