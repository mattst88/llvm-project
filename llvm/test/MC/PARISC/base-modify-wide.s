// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// Wide mode gives the word loads and stores with base modify a 16-bit
// displacement, as it does the long loads and stores.  GNU as takes one wider
// than 14 bits only as ldw,ma or ldw,mb, so that is how it prints.  There is
// no room for a space register, which memory-operand-invalid.s rejects.
// Every encoding here is what hppa64-unknown-linux-gnu-as gives, and GNU as
// reads back each line as printed.

	ldwm 169(%r2), %r3
// CHECK: ldwm 169(%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x01,0x52]
	ldwm -2248(%r3), %r4
// CHECK: ldwm -2248(%r3), %r4
// CHECK-SAME: encoding: [0x4c,0x64,0x2e,0x71]
	stwm %r4, -2248(%r3)
// CHECK: stwm %r4, -2248(%r3)
// CHECK-SAME: encoding: [0x6c,0x64,0x2e,0x71]
	stwm %r4, 64(%sp)
// CHECK: stwm %r4, 64(%r30)
// CHECK-SAME: encoding: [0x6f,0xc4,0x00,0x80]
	ldw,mb 20000(%r2), %r3
// CHECK: ldw,mb 20000(%r2), %r3
// CHECK-SAME: encoding: [0x5c,0x43,0x9c,0x44]
	ldw,ma 20000(%r2), %r3
// CHECK: ldw,ma 20000(%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x9c,0x40]
	stw,mb %r5, -20000(%r30)
// CHECK: stw,mb %r5, -20000(%r30)
// CHECK-SAME: encoding: [0x6f,0xc5,0xa3,0xc1]
	stw,ma %r5, -20000(%r30)
// CHECK: stw,ma %r5, -20000(%r30)
// CHECK-SAME: encoding: [0x7f,0xc5,0xa3,0xc5]
	ldw,mb -1000(%r2), %r3
// CHECK: ldwm -1000(%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x38,0x31]
	ldw,ma 1000(%r2), %r3
// CHECK: ldwm 1000(%r2), %r3
// CHECK-SAME: encoding: [0x4c,0x43,0x07,0xd0]
	ldw,mb 1000(%r2), %r3
// CHECK: ldw,mb 1000(%r2), %r3
// CHECK-SAME: encoding: [0x5c,0x43,0x07,0xd4]
	ldw,ma -1000(%r2), %r3
// CHECK: ldw,ma -1000(%r2), %r3
// CHECK-SAME: encoding: [0x5c,0x43,0x38,0x35]
	stw,mb %r4,8192(%r3)
// CHECK: stw,mb %r4, 8192(%r3)
// CHECK-SAME: encoding: [0x7c,0x64,0x40,0x04]
	stw,mb %r4,32764(%r3)
// CHECK: stw,mb %r4, 32764(%r3)
// CHECK-SAME: encoding: [0x7c,0x64,0xff,0xfc]
	stw,ma %r4,-32768(%r3)
// CHECK: stw,ma %r4, -32768(%r3)
// CHECK-SAME: encoding: [0x7c,0x64,0xc0,0x05]

// DIS: 0: ldwm 169(%r2), %r3
// DIS: 4: ldwm -2248(%r3), %r4
// DIS: 8: stwm %r4, -2248(%r3)
// DIS: c: stwm %r4, 64(%r30)
// DIS: 10: ldw,mb 20000(%r2), %r3
// DIS: 14: ldw,ma 20000(%r2), %r3
// DIS: 18: stw,mb %r5, -20000(%r30)
// DIS: 1c: stw,ma %r5, -20000(%r30)
// DIS: 20: ldwm -1000(%r2), %r3
// DIS: 24: ldwm 1000(%r2), %r3
// DIS: 28: ldw,mb 1000(%r2), %r3
// DIS: 2c: ldw,ma -1000(%r2), %r3
// DIS: 30: stw,mb %r4, 8192(%r3)
// DIS: 34: stw,mb %r4, 32764(%r3)
// DIS: 38: stw,ma %r4, -32768(%r3)
