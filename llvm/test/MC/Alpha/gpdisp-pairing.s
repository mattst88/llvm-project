# RUN: llvm-mc -triple=alpha-unknown-linux-gnu -filetype=obj %s \
# RUN:   | llvm-readobj -r - | FileCheck %s
# RUN: not llvm-mc -triple=alpha-unknown-linux-gnu -filetype=obj \
# RUN:   --defsym ERR=1 %s -o /dev/null 2>&1 | FileCheck %s --check-prefix=ERR \
# RUN:   --implicit-check-not=error:

## The relocation belongs on the ldah, whichever half comes first, and its
## addend is the distance from there to the lda.
# CHECK:      Section {{.*}} .rela.text {
# CHECK-NEXT:   0x4 R_ALPHA_GPDISP - 0xFFFFFFFFFFFFFFFC
# CHECK-NEXT:   0x8 R_ALPHA_GPDISP - 0x4
# CHECK-NEXT: }
	lda	$29, 0($29)	!gpdisp!1
	ldah	$29, 0($27)	!gpdisp!1
## A sequence number does not have to fit in 32 bits.
	ldah	$29, 0($27)	!gpdisp!4294967297
	lda	$29, 0($29)	!gpdisp!4294967297

.ifdef ERR
	ldah	$29, 0($27)	!gpdisp!2
# ERR-DAG: [[#@LINE-1]]:20: error: no lda !gpdisp!2 was found
	lda	$29, 0($29)	!gpdisp!3
# ERR-DAG: [[#@LINE-1]]:19: error: no ldah !gpdisp!3 was found
	ldah	$29, 0($27)	!gpdisp!4
	ldah	$29, 0($27)	!gpdisp!4
# ERR-DAG: [[#@LINE-1]]:20: error: !gpdisp!4 already names another ldah
	lda	$29, 0($29)	!gpdisp!4
	ldq	$29, 0($27)	!gpdisp!5
# ERR-DAG: [[#@LINE-1]]:19: error: !gpdisp requires an ldah or lda instruction
	ldah	$29, 0($27)	!gpdisp!0
# ERR-DAG: [[#@LINE-1]]:27: error: sequence number must be positive

	ldq	$1, x($29)	!literal!4294967302
	ldq	$1, 0($1)	!lituse_base!6
# ERR-DAG: [[#@LINE-1]]:17: error: no !literal!6 was found
.endif
