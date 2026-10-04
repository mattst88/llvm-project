// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -r - | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -r - | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj \
// RUN:   --defsym=ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// .reloc takes the ELF relocation names, and the relocations are the ones
// GNU as writes.  The BFD names are refused: GNU as writes an unrelated
// relocation for them.  BFD_RELOC_NONE is taken, because .cg_profile's
// relocations use it; it is R_PARISC_NONE, where GNU as writes PCREL22F.

// CHECK:      Relocation section '.rela.rodata'
// CHECK-NEXT: Offset
// CHECK-NEXT: {{0+}}0 {{.*}} R_PARISC_SEGREL32 {{0+}} d + 0
// CHECK-NEXT: {{0+}}4 {{.*}} R_PARISC_DIR32 {{0+}} d + 4
// CHECK-NEXT: {{0+}}8 {{.*}} R_PARISC_NONE {{0+}} d + 0
// CHECK-NEXT: {{0+}}c {{.*}} R_PARISC_NONE {{0+}} d + 0
// CHECK-EMPTY:

	.data
d:	.word 0
	.section .rodata
	.reloc ., R_PARISC_SEGREL32, d
	.word 0
	.reloc ., R_PARISC_DIR32, d+4
	.word 0
	.reloc ., R_PARISC_NONE, d
	.word 0
	.reloc ., BFD_RELOC_NONE, d
	.word 0

.ifdef ERR
// ERR: :[[#@LINE+1]]:12: error: unknown relocation name
	.reloc 0, BFD_RELOC_32, d
// ERR: :[[#@LINE+1]]:12: error: unknown relocation name
	.reloc 0, R_PARISC_BOGUS, d
.endif
