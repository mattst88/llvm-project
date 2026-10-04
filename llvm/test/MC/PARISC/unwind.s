// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -S -r -s -x .PARISC.unwind - \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -S -r -s -x .PARISC.unwind - \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj \
// RUN:   --defsym=ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// Each procedure gets a 16-byte .PARISC.unwind entry when it reaches its
// first .exit: SEGREL32 words for its start and for the last word before the
// .exit, then the .callinfo descriptor.  The relocations, the descriptor
// words and the function sizes are what GNU as writes, narrow and wide.  GNU
// as also sets SHF_INFO_LINK with sh_info naming .text; we do not.

// NARROW: .PARISC.unwind PROGBITS {{[0-9a-f]+}} {{[0-9a-f]+}} 000020 04 A 0 0 4
// WIDE:   .PARISC.unwind LOPROC+0x1 {{[0-9a-f]+}} {{[0-9a-f]+}} 000020 04 A 0 0 4

// CHECK:      Relocation section '.rela.PARISC.unwind'
// CHECK-NEXT: Offset
// CHECK-NEXT: 00000000 {{.*}} R_PARISC_SEGREL32 {{0+}} .text + 0
// CHECK-NEXT: 00000004 {{.*}} R_PARISC_SEGREL32 {{0+}} .text + 0
// CHECK-NEXT: 00000010 {{.*}} R_PARISC_SEGREL32 {{0+}} .text + 10
// CHECK-NEXT: 00000014 {{.*}} R_PARISC_SEGREL32 {{0+}} .text + 10

// CHECK: {{0+}}10 4 FUNC LOCAL DEFAULT {{[0-9]+}} g
// CHECK: {{0+}}00 4 FUNC GLOBAL DEFAULT {{[0-9]+}} f

// CHECK:      Hex dump of section '.PARISC.unwind':
// CHECK-NEXT: 0x00000000 00000000 00000000 08630018 00000010
// CHECK-NEXT: 0x00000010 00000000 00000000 c8000000 40000000

	.text
	.globl f
f:
	.proc
	.callinfo frame=128,calls,save_rp,entry_gr=5,entry_fr=14,save_sp
	.entry
	nop
	.exit
	bv %r0(%r2)
	nop
	nop
	.procend
	.data
d:	.word 1
	.text
g:	.proc
	.callinfo no_unwind,millicode,hpux_int,no_calls
	.entry
	nop
	.exit
	.procend

.ifdef ERR
a:	.proc
// ERR: :[[#@LINE+1]]:2: error: missing .callinfo
	.entry
// ERR: :[[#@LINE+1]]:2: error: no .entry for this .exit
	.exit
// ERR: :[[#@LINE+1]]:2: error: missing .callinfo for this procedure
	.procend
b:	.proc
	.callinfo
// ERR: :[[#@LINE+1]]:2: error: no .entry for this .exit
	.exit
	.procend
c:	.proc
	.callinfo
	.entry
// ERR: :[[#@LINE+1]]:2: error: missing .exit for a .entry
	.procend
e:	.proc
// ERR: :[[#@LINE+1]]:12: error: frame must be a multiple of 8
	.callinfo frame=6
// ERR: :[[#@LINE+1]]:12: error: entry_gr must be in the range 3..18
	.callinfo entry_gr=19
	.procend
.endif
