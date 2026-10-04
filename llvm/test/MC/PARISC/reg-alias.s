// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -t - | FileCheck %s --check-prefix=SYM

// `name: .reg %rN` names a register, as the kernel's asmregs.h does.  The
// label is not a location: GNU as puts it in its register section and writes
// no symbol, and neither do we.  The bytes match GNU as.

arg0:	.reg %r26
rp:	.REG %r2
sar2:	.reg %cr11
sp2:	.reg %sr2

	.text
f:
// CHECK: copy %r26, %r3 ; encoding: [0x08,0x1a,0x02,0x43]
	copy arg0,%r3
// CHECK: bv %r0(%r2) ; encoding: [0xe8,0x40,0xc0,0x00]
	bv %r0(rp)
// CHECK: mtctl %r1,%cr11 ; encoding: [0x01,0x61,0x18,0x40]
	mtctl %r1,sar2
// CHECK: mtsp %r1, %sr2 ; encoding: [0x00,0x01,0x98,0x20]
	mtsp %r1,sp2

// SYM:      SYMBOL TABLE:
// SYM-NEXT: 00000000 l .text 00000000 f
// SYM-NOT:  {{.}}
