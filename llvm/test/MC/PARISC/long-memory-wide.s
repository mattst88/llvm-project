// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// Wide mode gives ldo and the long loads and stores a 16-bit displacement: the
// two bits above the 14-bit field, which narrow mode spends on a space
// register, hold the next two bits of the value, flipped when it is negative.
// Those bits leave no room for a space register, which
// memory-operand-invalid.s rejects.  Every encoding here is what
// hppa64-unknown-linux-gnu-as gives, and GNU as reads back each line as
// printed.

	ldw 14592(%r3),%r5
// CHECK: ldw 14592(%r3), %r5
// CHECK-SAME: encoding: [0x48,0x65,0x72,0x00]
	ldw -14060(%r2),%r1
// CHECK: ldw -14060(%r2), %r1
// CHECK-SAME: encoding: [0x48,0x41,0x52,0x29]
	stw %r1,-32768(%r3)
// CHECK: stw %r1, -32768(%r3)
// CHECK-SAME: encoding: [0x68,0x61,0xc0,0x01]
	stw %r1,32764(%r3)
// CHECK: stw %r1, 32764(%r3)
// CHECK-SAME: encoding: [0x68,0x61,0xff,0xf8]
	ldb 32767(%r3),%r5
// CHECK: ldb 32767(%r3), %r5
// CHECK-SAME: encoding: [0x40,0x65,0xff,0xfe]
	ldh -8193(%r3),%r5
// CHECK: ldh -8193(%r3), %r5
// CHECK-SAME: encoding: [0x44,0x65,0x7f,0xff]
	sth %r5,-9000(%r3)
// CHECK: sth %r5, -9000(%r3)
// CHECK-SAME: encoding: [0x64,0x65,0x79,0xb1]
	stb %r5,8192(%r3)
// CHECK: stb %r5, 8192(%r3)
// CHECK-SAME: encoding: [0x60,0x65,0x40,0x00]
	ldd 16384(%r3),%r5
// CHECK: ldd 16384(%r3), %r5
// CHECK-SAME: encoding: [0x50,0x65,0x80,0x00]
	std %r5,-32768(%r3)
// CHECK: std %r5, -32768(%r3)
// CHECK-SAME: encoding: [0x70,0x65,0xc0,0x01]
	ldd 32760(%r3),%r5
// CHECK: ldd 32760(%r3), %r5
// CHECK-SAME: encoding: [0x50,0x65,0xff,0xf0]
	ldo 20000(%r3),%r4
// CHECK: ldo 20000(%r3), %r4
// CHECK-SAME: encoding: [0x34,0x64,0x9c,0x40]
	ldo -32768(%r3),%r4
// CHECK: ldo -32768(%r3), %r4
// CHECK-SAME: encoding: [0x34,0x64,0xc0,0x01]
	ldi 32767,%r4
// CHECK: ldo 32767(%r0), %r4
// CHECK-SAME: encoding: [0x34,0x04,0xff,0xfe]

// DIS: 0: ldw 14592(%r3), %r5
// DIS: 4: ldw -14060(%r2), %r1
// DIS: 8: stw %r1, -32768(%r3)
// DIS: c: stw %r1, 32764(%r3)
// DIS: 10: ldb 32767(%r3), %r5
// DIS: 14: ldh -8193(%r3), %r5
// DIS: 18: sth %r5, -9000(%r3)
// DIS: 1c: stb %r5, 8192(%r3)
// DIS: 20: ldd 16384(%r3), %r5
// DIS: 24: std %r5, -32768(%r3)
// DIS: 28: ldd 32760(%r3), %r5
// DIS: 2c: ldo 20000(%r3), %r4
// DIS: 30: ldo -32768(%r3), %r4
// DIS: 34: ldo 32767(%r0), %r4
