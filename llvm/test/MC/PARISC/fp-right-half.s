// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// The right halves of the FP registers, %frNR.  A single-precision FP op with
// any right-half operand takes the 0x0e form, whose fields carry the half, and
// is the 0x0c form otherwise, as GNU as chooses; xmpyu is 0x0e only.  The word
// loads and stores carry the half in bit 6 (short and indexed forms) or bit 1
// (long forms).  All expected bytes match GNU as byte-for-byte.

// CHECK: fcpy,sgl %fr23L, %fr24L ; encoding: [0x32,0xe0,0x40,0x18]
	fcpy,sgl %fr23,%fr24
// CHECK: fcpy,sgl %fr23L, %fr24L ; encoding: [0x32,0xe0,0x40,0x18]
	fcpy,sgl %fr23L,%fr24L
// CHECK: fcpy,sgl %fr23L, %fr24R ; encoding: [0x3a,0xe0,0x40,0x58]
	fcpy,sgl %fr23L,%fr24R
// CHECK: fcpy,sgl %fr23R, %fr24L ; encoding: [0x3a,0xe0,0x40,0x98]
	fcpy,sgl %fr23R,%fr24
// CHECK: fadd,sgl %fr4L, %fr5L, %fr6L ; encoding: [0x30,0x85,0x06,0x06]
	fadd,sgl %fr4,%fr5,%fr6
// CHECK: fadd,sgl %fr4L, %fr5L, %fr6L ; encoding: [0x30,0x85,0x06,0x06]
	fadd,sgl %fr4L,%fr5L,%fr6L
// CHECK: fadd,sgl %fr4R, %fr5L, %fr6R ; encoding: [0x38,0x85,0x06,0xc6]
	fadd,sgl %fr4R,%fr5L,%fr6R
// CHECK: fadd,sgl %fr4L, %fr5R, %fr6L ; encoding: [0x38,0x85,0x16,0x06]
	fadd,sgl %fr4L,%fr5R,%fr6L
// CHECK: fmpy,sgl %fr4R, %fr5R, %fr6R ; encoding: [0x38,0x85,0x56,0xc6]
	fmpy,sgl %fr4R,%fr5R,%fr6R
// CHECK: fcmp,sgl,= %fr4R, %fr5L ; encoding: [0x38,0x85,0x04,0x84]
	fcmp,sgl,= %fr4R,%fr5L
// CHECK: fcmp,sgl,= %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x04]
	fcmp,sgl,= %fr4,%fr5
// CHECK: fcnvxf,sgl,sgl %fr4R, %fr5R ; encoding: [0x38,0x80,0x82,0xc5]
	fcnvxf,sgl,sgl %fr4R,%fr5R
// CHECK: fcnvff,sgl,dbl %fr4R, %fr5 ; encoding: [0x38,0x80,0x22,0x85]
	fcnvff,sgl,dbl %fr4R,%fr5
// CHECK: fcnvff,dbl,sgl %fr4, %fr5R ; encoding: [0x38,0x80,0x0a,0x45]
	fcnvff,dbl,sgl %fr4,%fr5R
// CHECK: fcnvxf,sgl,dbl %fr4R, %fr5 ; encoding: [0x38,0x80,0xa2,0x85]
	fcnvxf,sgl,dbl %fr4R,%fr5
// CHECK: fcnvfxt,dbl,sgl %fr4, %fr5R ; encoding: [0x38,0x81,0x8a,0x45]
	fcnvfxt,dbl,sgl %fr4,%fr5R
// CHECK: xmpyu %fr4R, %fr5R, %fr6 ; encoding: [0x38,0x85,0x57,0x86]
	xmpyu %fr4R,%fr5R,%fr6
// CHECK: xmpyu %fr4L, %fr5R, %fr6 ; encoding: [0x38,0x85,0x57,0x06]
	xmpyu %fr4L,%fr5R,%fr6
// CHECK: fabs,sgl %fr4R, %fr4R ; encoding: [0x38,0x80,0x60,0xc4]
	fabs,sgl %fr4R,%fr4R
// CHECK: fsqrt,sgl %fr4R, %fr5L ; encoding: [0x38,0x80,0x80,0x85]
	fsqrt,sgl %fr4R,%fr5L
// CHECK: fldws 4(%r3), %fr4R ; encoding: [0x24,0x68,0x10,0x44]
	fldw 4(%r3),%fr4R
// CHECK: fldws -4(%r3), %fr4L ; encoding: [0x24,0x79,0x10,0x04]
	fldw -4(%r3),%fr4L
// CHECK: fstws %fr4R, 8(%r3) ; encoding: [0x24,0x70,0x12,0x44]
	fstw %fr4R,8(%r3)
// CHECK: fldw 1024(%r3), %fr4R ; encoding: [0x5c,0x64,0x08,0x02]
	fldw 1024(%r3),%fr4R
// CHECK: fstw %fr4R, 1024(%r3) ; encoding: [0x7c,0x64,0x08,0x02]
	fstw %fr4R,1024(%r3)
// CHECK: fldw,ma 4(%r3), %fr4R ; encoding: [0x24,0x68,0x10,0x64]
	fldw,ma 4(%r3),%fr4R
// CHECK: fldw,mb 1024(%r3), %fr4R ; encoding: [0x58,0x64,0x08,0x06]
	fldw,mb 1024(%r3),%fr4R
// CHECK: fldw 4(%sr1,%r3), %fr5R ; encoding: [0x24,0x68,0x50,0x45]
	fldws 4(%sr1,%r3),%fr5R
// CHECK: fdiv,sgl %fr22R, %fr23R, %fr24R ; encoding: [0x3a,0xd7,0x76,0xd8]
	fdiv,sgl %fr22R,%fr23R,%fr24R
// CHECK: fsub,sgl %fr0L, %fr4R, %fr4R ; encoding: [0x38,0x04,0x36,0x44]
	fsub,sgl %fr0,%fr4R,%fr4R

.ifdef ERR
// GNU as takes these and emits a word with the half bit in another field.
// ERR: [[@LINE+1]]:2: error: expected a double-precision FP register
	fadd,dbl %fr4R,%fr5,%fr6
// ERR: [[@LINE+1]]:2: error: expected a double-precision FP register
	fcpy,dbl %fr4,%fr5R
// ERR: [[@LINE+1]]:2: error: expected a double-precision FP register
	fcmp,dbl,= %fr4R,%fr5
// ERR: [[@LINE+1]]:2: error: expected an FP register
	fldd 8(%r3),%fr4R
.endif
