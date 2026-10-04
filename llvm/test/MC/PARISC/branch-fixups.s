// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --filetype=obj %s -o %t.o
// RUN: llvm-objdump -dr --triple=hppa-unknown-linux-gnu %t.o | FileCheck %s

// Fixup/relocation regressions, invisible to the -filetype=asm CodeGen tests.

	.text
// A branch whose word displacement exceeds 0x400 exercises the assemble_17
// scrambler's high field.  A field-split off-by-one here (fixed) sent large
// branches -- e.g. the fault-vector stubs -- into the wrong function.
// CHECK: e8 44 00 00 {{.*}}bl
	bl faraway,%r2
// The %r0-link form is the tail-call encoding (isCodeGenOnly), so it does not
// disassemble back to a mnemonic; the encoded bytes are what this guards.
// CHECK: e8 03 1f fc
	b,l faraway,%r0
	.space 0x8000
faraway:
	nop

// be and be,l with an R%symbol offset relocate via R_PARISC_DIR17R, the part
// below the L% in the base register, and with the bare symbol via
// R_PARISC_DIR17F, the whole address.  As GNU as does.
// CHECK: R_PARISC_DIR17R sym
	be R%sym(%sr7,%r1)
// CHECK: R_PARISC_DIR17F sym
	be,n sym(%sr4,%r0)
// CHECK: R_PARISC_DIR17R sym+0x8
	ble R%sym+8(%sr4,%r1)
// CHECK: R_PARISC_DIR17F sym-0x4
	be,l sym-4(%r1),%sr0,%r31
	.import sym,code
// Resolved here, R% keeps the eleven bits below the split, 0x744, and the
// bare symbol all of it.
	abs = 0x12744
// CHECK: e0 20 2e 88 {{.*}}be 1860(%sr4,%r1)
	be R%abs(%sr4,%r1)
// CHECK: e0 09 2e 88 {{.*}}be 75588(%sr4,%r0)
	be abs(%sr4,%r0)

// gate is a PCREL17F branch (opcode 0x3a with the gate bit).
// CHECK: R_PARISC_PCREL17F gsym
	gate gsym,%r0
	.import gsym,code
