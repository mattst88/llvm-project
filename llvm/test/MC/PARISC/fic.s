// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// fic has two forms.  PA 1.x's names a space register in three bits, where
// zero is %sr0; PA 2.0 added one without, in the space the base selects.  The
// assembler wrote the first for both, flushing %sr0's space, and the
// disassembler printed a zero field as no space register.  The encodings are
// GNU as's, the narrow ones under .level 2.0.

// CHECK: fic %r0(%r19) ; encoding: [0x06,0x60,0x13,0xc0]
	fic %r0(%r19)
// CHECK: fic,m %r1(%r19) ; encoding: [0x06,0x61,0x13,0xe0]
	fic,m %r1(%r19)
// CHECK: fic %r0(%sr0,%r19) ; encoding: [0x06,0x60,0x02,0x80]
	fic %r0(%sr0,%r19)
// CHECK: fic,m %r0(%sr5,%r19) ; encoding: [0x06,0x60,0x62,0xa0]
	fic,m %r0(%sr5,%r19)
// The other instruction-side operations have only the first form.
// CHECK: fice %r1(%sr0,%r19) ; encoding: [0x06,0x61,0x02,0xc0]
	fice %r1(%sr0,%r19)
// CHECK: iitlba %r3, (%sr7,%r4) ; encoding: [0x04,0x83,0xe0,0x40]
	iitlba %r3,(%sr7,%r4)

// DIS: 0: 06 60 13 c0 fic %r0(%r19)
// DIS: 4: 06 61 13 e0 fic,m %r1(%r19)
// DIS: 8: 06 60 02 80 fic %r0(%sr0,%r19)
// DIS: c: 06 60 62 a0 fic,m %r0(%sr5,%r19)
// DIS: 10: 06 61 02 c0 fice %r1(%sr0,%r19)
// DIS: 14: 04 83 e0 40 iitlba %r3, (%sr7,%r4)
