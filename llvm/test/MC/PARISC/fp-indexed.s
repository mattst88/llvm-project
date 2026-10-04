// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s

// The FP indexed loads and stores, word and double, with the scale (,s) and
// base-modify (,m) completers and both (,sm, which GNU as also reads as
// ,s,m).  A word register may be either half.  A plain number is the index
// register.  All expected bytes match GNU as byte-for-byte.

// CHECK: fldwx %r5(%r3), %fr4L ; encoding: [0x24,0x65,0x00,0x04]
	fldwx %r5(%r3),%fr4
// CHECK: fldwx %r5(%r3), %fr4R ; encoding: [0x24,0x65,0x00,0x44]
	fldwx %r5(%r3),%fr4R
// CHECK: fldwx,s %r5(%r3), %fr4L ; encoding: [0x24,0x65,0x20,0x04]
	fldwx,s %r5(%r3),%fr4
// CHECK: fldwx,m %r5(%r3), %fr4L ; encoding: [0x24,0x65,0x00,0x24]
	fldwx,m %r5(%r3),%fr4
// CHECK: fldwx,sm %r5(%sr2,%r3), %fr4R ; encoding: [0x24,0x65,0xa0,0x64]
	fldwx,sm %r5(%sr2,%r3),%fr4R
// CHECK: fstwx %fr4R, %r5(%r3) ; encoding: [0x24,0x65,0x02,0x44]
	fstwx %fr4R,%r5(%r3)
// CHECK: fstwx,s %fr4L, %r5(%sr1,%r3) ; encoding: [0x24,0x65,0x62,0x04]
	fstwx,s %fr4,%r5(%sr1,%r3)
// CHECK: fstwx,sm %fr4L, %r5(%r3) ; encoding: [0x24,0x65,0x22,0x24]
	fstwx,sm %fr4,%r5(%r3)
// CHECK: flddx,s %r5(%r3), %fr4 ; encoding: [0x2c,0x65,0x20,0x04]
	flddx,s %r5(%r3),%fr4
// CHECK: flddx,m %r5(%r3), %fr4 ; encoding: [0x2c,0x65,0x00,0x24]
	flddx,m %r5(%r3),%fr4
// CHECK: flddx,sm %r5(%sr3,%r3), %fr31 ; encoding: [0x2c,0x65,0xe0,0x3f]
	flddx,sm %r5(%sr3,%r3),%fr31
// CHECK: fstdx,s %fr4, %r5(%r3) ; encoding: [0x2c,0x65,0x22,0x04]
	fstdx,s %fr4,%r5(%r3)
// CHECK: fstdx,m %fr4, %r5(%r3) ; encoding: [0x2c,0x65,0x02,0x24]
	fstdx,m %fr4,%r5(%r3)
// CHECK: fstdx,sm %fr4, %r5(%r3) ; encoding: [0x2c,0x65,0x22,0x24]
	fstdx,sm %fr4,%r5(%r3)
// CHECK: ldwx,sm %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x20,0xa4]
	ldwx,sm %r5(%r3),%r4
// CHECK: fldwx %r0(%r3), %fr4L ; encoding: [0x24,0x60,0x00,0x04]
	fldwx 0(%r3),%fr4
// CHECK: fldwx %r5(%r3), %fr4L ; encoding: [0x24,0x65,0x00,0x04]
	fldwx 5(%r3),%fr4
// CHECK: fldwx,sm %r5(%r3), %fr4L ; encoding: [0x24,0x65,0x20,0x24]
	fldwx,s,m %r5(%r3),%fr4
