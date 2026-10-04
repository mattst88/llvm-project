// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --filetype=obj %s -o %t.o
// RUN: llvm-objdump -r %t.o | FileCheck %s

// Relocation regressions that only appear in the object's relocation records,
// never in a disassembled .text diff.

// A PC-relative branch to a local defined symbol must keep the named symbol
// (addend 0), not be reduced to a section symbol + offset.  The PA-RISC linker
// builds long-branch stubs keyed by the relocation's symbol and ignores the
// addend, so a "section+offset" branch stubs to the section base -- which sent
// a kernel call into the wrong function.
// CHECK: RELOCATION RECORDS FOR [.text]:
// CHECK-NEXT: OFFSET   TYPE                     VALUE
// CHECK-NEXT: {{[0-9a-f]+}} R_PARISC_PCREL17F        callee{{$}}

// A 32-bit PC-relative data reference (".long label - .", as used by
// .altinstructions / __ex_table / .eh_frame) becomes R_PARISC_PCREL32.  The
// PA-RISC linker resolves it with an 8-byte PC bias, so the assembler must add
// 8 to the stored addend (matching GNU as); otherwise apply_alternatives() and
// exception fixups land two instructions early.  `tgt` sits at .text+0x8, the
// expression subtracts 4, and with the +8 bias the stored addend is 0x10.
// CHECK: RELOCATION RECORDS FOR [.altinstructions]:
// CHECK-NEXT: OFFSET   TYPE                     VALUE
// CHECK-NEXT: 00000000 R_PARISC_PCREL32         .text+0x10

	.text
	nop
	nop
tgt:
	nop
.L0:

	.section .altinstructions,"a"
.L1:
	.long .L0-4-.L1

// The immediate ops emit their relocation from the EncoderMethod: ldil/addil
// L%sym -> R_PARISC_DIR21L, ldo R%sym -> R_PARISC_DIR14R.
// CHECK: RELOCATION RECORDS FOR [.text.imm]:
// CHECK-NEXT: OFFSET   TYPE                     VALUE
// CHECK-NEXT: {{0*}} R_PARISC_DIR21L          sym
// CHECK-NEXT: {{0*}}4 R_PARISC_DIR14R          sym
// CHECK-NEXT: {{0*}}8 R_PARISC_DIR21L          sym

	.text
	bl callee,%r2
	nop
	.section .text.callee,"ax"
callee:
	bv,n %r0(%r2)

	.section .text.imm,"ax"
	ldil L%sym,%r5
	ldo R%sym(%r5),%r6
	addil L%sym,%r8
