// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s

// FP arithmetic, copies, conversions and compares, and xmpyu.  The format and
// fcmp's condition are completers of the mnemonic; the '!' of a negated
// condition is also the statement separator.  A single-precision operand
// may be written as the whole register (%fr4 for %fr4L), as gas allows.  All
// expected bytes match GNU as byte-for-byte.

// CHECK: fadd,dbl %fr4, %fr5, %fr6 ; encoding: [0x30,0x85,0x0e,0x06]
	fadd,dbl %fr4,%fr5,%fr6
// CHECK: fsub,sgl %fr4L, %fr5L, %fr6L ; encoding: [0x30,0x85,0x26,0x06]
	fsub,sgl %fr4L,%fr5L,%fr6L
// CHECK: fmpy,sgl %fr4L, %fr5L, %fr6L ; encoding: [0x30,0x85,0x46,0x06]
	fmpy,sgl %fr4,%fr5,%fr6
// CHECK: fdiv,dbl %fr7, %fr8, %fr9 ; encoding: [0x30,0xe8,0x6e,0x09]
	fdiv,dbl %fr7,%fr8,%fr9
// CHECK: fsqrt,sgl %fr4L, %fr5L ; encoding: [0x30,0x80,0x80,0x05]
	fsqrt,sgl %fr4L,%fr5L
// CHECK: fabs,dbl %fr10, %fr11 ; encoding: [0x31,0x40,0x68,0x0b]
	fabs,dbl %fr10,%fr11
// CHECK: fcmp,dbl,!<= %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x13]
	fcmp,dbl,!<= %fr4,%fr5
// CHECK: fcmp,sgl,? %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x02]
	fcmp,sgl,? %fr4L,%fr5L
// CHECK: fcmp,sgl,!? %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x1c]
	fcmp,sgl,!? %fr4L,%fr5L
// CHECK: fcmp,dbl,<> %fr4, %fr5 ; encoding: [0x30,0x85,0x0c,0x19]
	fcmp,dbl,<> %fr4,%fr5
// CHECK: fcmp,dbl,= %fr22, %fr31 ; encoding: [0x32,0xdf,0x0c,0x04]
	fcmp,dbl,= %fr22,%fr31
// CHECK: fcnvff,sgl,dbl %fr4L, %fr5 ; encoding: [0x30,0x80,0x22,0x05]
	fcnvff,sgl,dbl %fr4L,%fr5
// CHECK: fcnvff,dbl,sgl %fr4, %fr5L ; encoding: [0x30,0x80,0x0a,0x05]
	fcnvff,dbl,sgl %fr4,%fr5L
// CHECK: fcnvxf,sgl,dbl %fr4L, %fr5 ; encoding: [0x30,0x80,0xa2,0x05]
	fcnvxf,sgl,dbl %fr4L,%fr5
// CHECK: fcnvfxt,dbl,sgl %fr4, %fr5L ; encoding: [0x30,0x81,0x8a,0x05]
	fcnvfxt,dbl,sgl %fr4,%fr5L
// CHECK: fcpy,dbl %fr0, %fr12 ; encoding: [0x30,0x00,0x48,0x0c]
	fcpy,dbl %fr0,%fr12
// CHECK: fadd,dbl %fr4, %fr5, %fr6 ; encoding: [0x30,0x85,0x0e,0x06]
	FADD,DBL %fr4,%fr5,%fr6
// CHECK: ftest ; encoding: [0x30,0x00,0x24,0x20]
	ftest
// CHECK: xmpyu %fr4L, %fr5L, %fr6 ; encoding: [0x38,0x85,0x47,0x06]
	xmpyu %fr4L,%fr5L,%fr6
