// RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t.o
// RUN: llvm-readelf -r %t.o | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu %s | FileCheck --check-prefix=ASM %s

// The field selectors GNU as accepts and the compiler prints.  A selector
// written with a quote binds tighter than the expression parser would: the
// lexer folds LT'sym into one token, so the assembler splits it back apart.

	.text
	.globl _start
_start:
// The absolute selectors, in both the % spelling the compiler prints and the
// quote spelling GNU as uses.
	ldil L%sym, %r1
	ldo R%sym(%r1), %r2
	ldil L'sym, %r3
	ldo R'sym(%r3), %r4

// The DLT (GOT) pair.
	addil LT'sym, %r27
	ldw RT'sym(%r1), %r5

// A procedure label, and its two halves.
	ldil LP%fn, %r6
	ldo RP%fn(%r6), %r7

// Thread-local storage: each mode is a selector plus one of the magic $tls_*$
// symbols.  Initial exec and the dynamic descriptors go through the DLT;
// local exec and local dynamic's per-variable offset are direct.
	addil LR'tvar-$tls_leoff$, %r27
	ldo RR'tvar-$tls_leoff$(%r1), %r8
	addil LT'tvar-$tls_ieoff$, %r27
	ldw RT'tvar-$tls_ieoff$(%r1), %r9
	addil LT'tvar-$tls_gdidx$, %r27
	ldo RT'tvar-$tls_gdidx$(%r1), %r10
	addil LT'tvar-$tls_ldidx$, %r27
	ldo RT'tvar-$tls_ldidx$(%r1), %r11
	addil LR'tvar-$tls_dtpoff$, %r27
	ldo RR'tvar-$tls_dtpoff$(%r1), %r12

// A PC-relative pair subtracts the magic $PIC_pcrel$0, with any addend after
// it, as gcc writes a position-independent long millicode call.
	mfia %r1
	addil L'$$divI-$PIC_pcrel$0+12, %r1
	ldo R'$$divI-$PIC_pcrel$0+16(%r1), %r1
	addil L'sym-$PIC_pcrel$0, %r1

// A datum's distance from $global$, which position-independent code keeps in
// %r19: the data-pointer-relative pair, with any addend after the symbol.
	addil LR'sym-$global$, %r19
	ldo RR'sym-$global$+8(%r1), %r13

// A function descriptor is written as data.
	.data
	.word P%fn

// CHECK:      R_PARISC_DIR21L  {{.*}} sym
// CHECK-NEXT: R_PARISC_DIR14R  {{.*}} sym
// CHECK-NEXT: R_PARISC_DIR21L  {{.*}} sym
// CHECK-NEXT: R_PARISC_DIR14R  {{.*}} sym
// CHECK-NEXT: R_PARISC_DLTIND21L {{.*}} sym
// CHECK-NEXT: R_PARISC_DLTIND14R {{.*}} sym
// CHECK-NEXT: R_PARISC_PLABEL21L {{.*}} fn
// CHECK-NEXT: R_PARISC_PLABEL14R {{.*}} fn
// CHECK-NEXT: R_PARISC_TPREL21L {{.*}} tvar
// CHECK-NEXT: R_PARISC_TPREL14R {{.*}} tvar
// CHECK-NEXT: R_PARISC_LTOFF_TP21L {{.*}} tvar
// CHECK-NEXT: R_PARISC_LTOFF_TP14R {{.*}} tvar
// CHECK-NEXT: R_PARISC_TLS_GD21L {{.*}} tvar
// CHECK-NEXT: R_PARISC_TLS_GD14R {{.*}} tvar
// CHECK-NEXT: R_PARISC_TLS_LDM21L {{.*}} tvar
// CHECK-NEXT: R_PARISC_TLS_LDM14R {{.*}} tvar
// CHECK-NEXT: R_PARISC_TLS_LDO21L {{.*}} tvar
// CHECK-NEXT: R_PARISC_TLS_LDO14R {{.*}} tvar
// CHECK-NEXT: R_PARISC_PCREL21L {{.*}} $$divI + c
// CHECK-NEXT: R_PARISC_PCREL14R {{.*}} $$divI + 10
// CHECK-NEXT: R_PARISC_PCREL21L {{.*}} sym + 0
// CHECK-NEXT: R_PARISC_DPREL21L {{.*}} sym + 0
// CHECK-NEXT: R_PARISC_DPREL14R {{.*}} sym + 8
// CHECK:      R_PARISC_PLABEL32 {{.*}} fn

// Printing writes a selector in the one spelling the compiler uses, so this
// output assembles again -- the quote spellings of the absolute selectors come
// back as L% and R%.
// ASM: ldil L%sym, %r1
// ASM: ldo R%sym(%r1), %r2
// ASM: ldil L%sym, %r3
// ASM: ldo R%sym(%r3), %r4
// ASM: addil LT'sym, %r27
// ASM: ldw RT'sym(%r1), %r5
// ASM: ldil LP%fn, %r6
// ASM: ldo RP%fn(%r6), %r7
// ASM: addil LR'tvar-$tls_leoff$, %r27
// ASM: ldo RR'tvar-$tls_leoff$(%r1), %r8
// ASM: addil LT'tvar-$tls_ieoff$, %r27
// ASM: addil LT'tvar-$tls_gdidx$, %r27
// ASM: addil LT'tvar-$tls_ldidx$, %r27
// ASM: addil LR'tvar-$tls_dtpoff$, %r27
// ASM: addil L'$$divI-$PIC_pcrel$0+12, %r1
// ASM: ldo R'$$divI-$PIC_pcrel$0+16(%r1), %r1
// ASM: addil L'sym-$PIC_pcrel$0, %r1
// ASM: addil LR'sym-$global$, %r19
// ASM: ldo RR'sym-$global$+8(%r1), %r13
// ASM: .long P%fn
