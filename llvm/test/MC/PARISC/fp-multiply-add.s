// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// PA 2.0's fused multiply-add fmpyfadd/fmpynfadd, and PA 1.1's fmpyadd and
// fmpysub, whose single-precision fields reach fr16-fr31 only.  With no
// format, GNU as takes both as single precision.  All expected bytes match
// GNU as.

// CHECK: fmpyfadd,dbl %fr4, %fr5, %fr6, %fr7 ; encoding: [0xb8,0x85,0x2c,0x07]
	fmpyfadd,dbl %fr4,%fr5,%fr6,%fr7
// CHECK: fmpyfadd,dbl %fr31, %fr31, %fr31, %fr31 ; encoding: [0xbb,0xff,0xee,0x1f]
	fmpyfadd,dbl %fr31,%fr31,%fr31,%fr31
// CHECK: fmpynfadd,dbl %fr1, %fr2, %fr3, %fr4 ; encoding: [0xb8,0x22,0x0e,0x24]
	fmpynfadd,dbl %fr1,%fr2,%fr3,%fr4
// CHECK: fmpyfadd,sgl %fr4L, %fr5R, %fr6L, %fr7R ; encoding: [0xb8,0x85,0x34,0x47]
	fmpyfadd,sgl %fr4,%fr5R,%fr6,%fr7R
// CHECK: fmpynfadd,sgl %fr4R, %fr5L, %fr6R, %fr7L ; encoding: [0xb8,0x85,0x25,0xa7]
	fmpynfadd,sgl %fr4R,%fr5,%fr6R,%fr7
// CHECK: fmpyfadd,sgl %fr31R, %fr31R, %fr31R, %fr31R ; encoding: [0xbb,0xff,0xf7,0xdf]
	fmpyfadd,sgl %fr31R,%fr31R,%fr31R,%fr31R
// CHECK: fmpyfadd,sgl %fr4L, %fr5L, %fr6L, %fr7L ; encoding: [0xb8,0x85,0x24,0x07]
	fmpyfadd %fr4,%fr5,%fr6,%fr7
// CHECK: fmpyadd,dbl %fr4, %fr5, %fr6, %fr7, %fr8 ; encoding: [0x18,0x85,0x41,0xc6]
	fmpyadd,dbl %fr4,%fr5,%fr6,%fr7,%fr8
// CHECK: fmpysub,dbl %fr16, %fr1, %fr2, %fr3, %fr31 ; encoding: [0x9a,0x01,0xf8,0xc2]
	fmpysub,dbl %fr16,%fr1,%fr2,%fr3,%fr31
// CHECK: fmpyadd,sgl %fr16L, %fr17L, %fr18L, %fr19L, %fr20L ; encoding: [0x18,0x01,0x20,0xe2]
	fmpyadd %fr16,%fr17,%fr18,%fr19,%fr20
// CHECK: fmpysub,sgl %fr16R, %fr17R, %fr18R, %fr19R, %fr20R ; encoding: [0x9a,0x11,0xa4,0xf2]
	fmpysub,sgl %fr16R,%fr17R,%fr18R,%fr19R,%fr20R
// CHECK: fmpysub,sgl %fr31L, %fr30R, %fr29L, %fr28R, %fr27L ; encoding: [0x99,0xfe,0x5f,0x2d]
	fmpysub,sgl %fr31,%fr30R,%fr29,%fr28R,%fr27

.ifdef ERR
// ERR: [[@LINE+1]]:2: error: expected a single-precision register in fr16-fr31
	fmpyadd,sgl %fr4,%fr17,%fr18,%fr19,%fr20
// ERR: [[@LINE+1]]:2: error: expected a double-precision FP register
	fmpyfadd,dbl %fr4R,%fr5,%fr6,%fr7
.endif
