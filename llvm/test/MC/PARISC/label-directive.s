// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -s - | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s \
// RUN:   -o /dev/null 2>&1 | FileCheck --check-prefix=ERR %s

// `.label name` is the HP spelling of `name:`, as GMP and libgcrypt's PA-RISC
// assembly write it, so it defines the symbol and makes it the label .proc
// takes.  The types and sizes are what GNU as writes.

	.text
	.globl f
	.label f
	.proc
	.callinfo
	.entry
	.label L$loop
	addib,> -1,%r24,L$loop
	nop
	bv %r0(%r2)
	nop
	.exit
	.procend

.ifdef ERR
// ERR: :[[#@LINE+1]]:9: error: invalid symbol redefinition
	.label f
// ERR: :[[#@LINE+1]]:9: error: expected a label name
	.label 1
.endif

// CHECK-DAG: {{0+}}0     0 NOTYPE  LOCAL  DEFAULT [[#]] L$loop
// CHECK-DAG: {{0+}}0    16 FUNC    GLOBAL DEFAULT [[#]] f
