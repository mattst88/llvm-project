# REQUIRES: alpha
## --relax rewrites a TLS call as a whole, so it leaves alone relocations that
## look like one but sit on other instructions. Here the argument is loaded
## rather than computed.
# RUN: llvm-mc -filetype=obj -triple=alpha-unknown-linux-gnu %s -o %t.o
# RUN: ld.lld -T %S/Inputs/alpha-gp.script %t.o -o %t
# RUN: llvm-objdump -d --no-show-raw-insn %t | FileCheck %s

# CHECK:      <_start>:
# CHECK-NEXT: ldq $16, {{-?[0-9]+}}($29)
# CHECK-NEXT: ldq $27, {{-?[0-9]+}}($29)
# CHECK-NEXT: jsr $26, ($27)
# CHECK-NEXT: ldah $29, {{-?[0-9]+}}($26)
# CHECK-NEXT: lda $29, {{-?[0-9]+}}($29)

	.text
	.globl _start
_start:
	.reloc ., R_ALPHA_TLSGD, x
	ldq $16, 0($29)
	ldq $27, __tls_get_addr($29)	!literal
.Lgd:
	jsr $26, ($27)
	.reloc .Lgd, R_ALPHA_LITUSE, 4
	ldgp $29, 0($26)
	ret

	.globl __tls_get_addr
	.type __tls_get_addr,@function
__tls_get_addr:
	ret

	.section .tdata,"awT",@progbits
	.globl x
x:	.long 42
