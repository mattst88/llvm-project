// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// The special function unit operations (opcode 0x04) and the coprocessor
// operation (0x0c) name a unit and an operation it defines, as completers in
// any base, and may nullify.  spop1 writes a register, spop2 reads one and
// spop3 two, and each form's operation is split around them.  The encodings
// are GNU as's.

	spop0,4,5
// CHECK: spop0,4,5 {{.*}} encoding: [0x10,0x00,0x01,0x05]
// DIS: 10 00 01 05 spop0,4,5
	spop0,0,0xfffff,n
// CHECK: spop0,0,1048575,n {{.*}} encoding: [0x13,0xff,0xf8,0x3f]
// DIS: 13 ff f8 3f spop0,0,1048575,n
	spop1,4,5 %r3
// CHECK: spop1,4,5 %r3 {{.*}} encoding: [0x10,0x00,0x2b,0x03]
// DIS: 10 00 2b 03 spop1,4,5 %r3
	spop1,7,0x7fff,n %r31
// CHECK: spop1,7,32767,n %r31 {{.*}} encoding: [0x13,0xff,0xfb,0xff]
// DIS: 13 ff fb ff spop1,7,32767,n %r31
	spop2,4,5 %r3
// CHECK: spop2,4,5 %r3 {{.*}} encoding: [0x10,0x60,0x05,0x05]
// DIS: 10 60 05 05 spop2,4,5 %r3
	spop2,1,0x7fff,n %r3
// CHECK: spop2,1,32767,n %r3 {{.*}} encoding: [0x10,0x7f,0xfc,0x7f]
// DIS: 10 7f fc 7f spop2,1,32767,n %r3
	spop3,4,5 %r3,%r4
// CHECK: spop3,4,5 %r3, %r4 {{.*}} encoding: [0x10,0x83,0x07,0x05]
// DIS: 10 83 07 05 spop3,4,5 %r3, %r4
	spop3,2,0x3ff,n %r3,%r4
// CHECK: spop3,2,1023,n %r3, %r4 {{.*}} encoding: [0x10,0x83,0xfe,0xbf]
// DIS: 10 83 fe bf spop3,2,1023,n %r3, %r4

	copr,4,5
// CHECK: copr,4,5 {{.*}} encoding: [0x30,0x00,0x01,0x05]
// DIS: 30 00 01 05 copr,4,5
	copr,7,0x3fffff,n
// CHECK: copr,7,4194303,n {{.*}} encoding: [0x33,0xff,0xff,0xff]
// DIS: 33 ff ff ff copr,7,4194303,n
// Units 0 and 1 are the FP coprocessor's: copr,0,0 is fid, and a unit-1 word
// that is no FP instruction does not decode.
	copr,0,0
// CHECK: copr,0,0 {{.*}} encoding: [0x30,0x00,0x00,0x00]
// DIS: 30 00 00 00 fid
	copr,1,5
// CHECK: copr,1,5 {{.*}} encoding: [0x30,0x00,0x00,0x45]
// DIS: 30 00 00 45 <unknown>
