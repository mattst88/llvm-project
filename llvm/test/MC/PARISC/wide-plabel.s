// RUN: llvm-mc -filetype=obj -triple=hppa64-unknown-linux-gnu %s -o %t64.o
// RUN: llvm-readelf -r %t64.o | FileCheck --check-prefix=WIDE %s
// RUN: llvm-mc -filetype=obj -triple=hppa-unknown-linux-gnu %s -o %t32.o
// RUN: llvm-readelf -r %t32.o | FileCheck --check-prefix=NARROW %s

// The P% selector means "the descriptor of this function" and does not name a
// width; the width of the datum it is written into picks the relocation.  At
// four bytes that is R_PARISC_PLABEL32 and at eight R_PARISC_FPTR64.
//
// The kernel depends on the eight-byte form: EXPORT_SYMBOL of a function on
// parisc64 expands to `.quad P%name`, and a plain address there sends every
// module call through that symbol into the first two words of its code read as
// a descriptor.

	.text
fn:
	bv %r0(%rp)

	.data
	.balign 8
	.quad P%fn
	.word P%fn

// WIDE:      R_PARISC_FPTR64 {{.*}} fn
// WIDE-NEXT: R_PARISC_PLABEL32 {{.*}} fn

// NARROW:      R_PARISC_FPTR64 {{.*}} fn
// NARROW-NEXT: R_PARISC_PLABEL32 {{.*}} fn
