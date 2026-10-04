// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s

// --show-encoding marks the bits a fixup fills.  On a big-endian word they
// count from the most significant bit; counted from the least, the marks
// covered the opcode and registers and llvm-mc aborted with "Encoder wrote
// into fixed up bit!".

foo:
// CHECK: ldo R%foo(%r1), %r1 ; encoding: [0x34,0x21,0b00AAAAAA,A]
	ldo R%foo(%r1),%r1
// CHECK: ldw R%foo(%r3), %r4 ; encoding: [0x48,0x64,0b00AAAAAA,A]
	ldw R%foo(%r3),%r4
// CHECK: ldil L%foo, %r1 ; encoding: [0x20,0b001AAAAA,A,A]
	ldil L%foo,%r1
// CHECK: addil LT'foo, %r19 ; encoding: [0x2a,0b011AAAAA,A,A]
	addil LT'foo,%r19
// CHECK: ldo RT'foo(%r1), %r5 ; encoding: [0x34,0x25,0b00AAAAAA,A]
	ldo RT'foo(%r1),%r5
