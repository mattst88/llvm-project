// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s

// An FP load or store names its register %frN or %frNL whatever its width,
// and the instruction takes the register of the width it moves.
// CHECK: fldws 8(%r3), %fr4L ; encoding: [0x24,0x70,0x10,0x04]
	fldw 8(%r3),%fr4
// CHECK: fldws 8(%r3), %fr4L ; encoding: [0x24,0x70,0x10,0x04]
	fldw 8(%r3),%fr4L
// CHECK: fstws %fr5L, -4(%r3) ; encoding: [0x24,0x79,0x12,0x05]
	fstws %fr5,-4(%r3)
// CHECK: fldds 8(%r3), %fr4 ; encoding: [0x2c,0x70,0x10,0x04]
	fldd 8(%r3),%fr4L
// CHECK: flddx %r5(%r3), %fr6 ; encoding: [0x2c,0x65,0x00,0x06]
	flddx %r5(%r3),%fr6L
