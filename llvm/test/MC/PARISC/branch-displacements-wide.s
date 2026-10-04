// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// b,l to %r2 is the 22-bit form, with its displacement's high bits in bits
// 25-21.  Every encoding and address here is what
// hppa64-unknown-linux-gnu-as and its objdump give.

	b,l 8388604,%r2
// CHECK: b,l 8388604, %r2
// CHECK-SAME: encoding: [0xeb,0xff,0xbf,0xfc]
	b,l -8388608,%r2
// CHECK: b,l -8388608, %r2
// CHECK-SAME: encoding: [0xe8,0x00,0xa0,0x01]
	b,l 262144,%r2
// CHECK: b,l 262144, %r2
// CHECK-SAME: encoding: [0xe8,0x20,0xa0,0x00]
	b,l -400000,%r2
// CHECK: b,l -400000, %r2
// CHECK-SAME: encoding: [0xeb,0xcf,0xab,0x01]

// DIS: 0: b,l 0x800004, %r2
// DIS: 4: b,l 0xffffffffff80000c, %r2
// DIS: 8: b,l 0x40010, %r2
// DIS: c: b,l 0xfffffffffff9e594, %r2
