// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// diag is opcode 0x05, and the processor interprets its other 26 bits.  The
// encodings are GNU as's; objdump prints the operand in hex.

	diag 0
// CHECK: diag 0 {{.*}} encoding: [0x14,0x00,0x00,0x00]
// DIS: 14 00 00 00 diag 0
	diag 1234
// CHECK: diag 1234 {{.*}} encoding: [0x14,0x00,0x04,0xd2]
// DIS: 14 00 04 d2 diag 1234
	diag 0x3ffffff
// CHECK: diag 67108863 {{.*}} encoding: [0x17,0xff,0xff,0xff]
// DIS: 17 ff ff ff diag 67108863
