// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// The ,o completer orders a load or store.  It is ,ma by a displacement of 0,
// which GNU as writes for it in both modes, so it prints as that.

	.level 2.0
	ldw,o 0(%r3),%r4
// CHECK: ldw,ma 0(%r3), %r4
// CHECK-SAME: encoding: [0x0c,0x60,0x10,0xa4]
// DIS: ldw,ma 0(%r3), %r4
	stw,o %r4,0(%r3)
// CHECK: stw,ma %r4,0(%r3)
// CHECK-SAME: encoding: [0x0c,0x64,0x12,0xa0]
// DIS: stw,ma %r4,0(%r3)
	ldd,o 0(%r3),%r4
// CHECK: ldd,ma 0(%r3), %r4
// CHECK-SAME: encoding: [0x0c,0x60,0x10,0xe4]
// DIS: ldd,ma 0(%r3), %r4
	std,o %r4,0(%r3)
// CHECK: std,ma %r4,0(%r3)
// CHECK-SAME: encoding: [0x0c,0x64,0x12,0xe0]
// DIS: std,ma %r4,0(%r3)
	ldb,o 0(%r3),%r4
// CHECK: ldb,ma 0(%r3), %r4
// CHECK-SAME: encoding: [0x0c,0x60,0x10,0x24]
// DIS: ldb,ma 0(%r3), %r4
	ldh,o 0(%r3),%r4
// CHECK: ldh,ma 0(%r3), %r4
// CHECK-SAME: encoding: [0x0c,0x60,0x10,0x64]
// DIS: ldh,ma 0(%r3), %r4
	stb,o %r4,0(%r3)
// CHECK: stb,ma %r4,0(%r3)
// CHECK-SAME: encoding: [0x0c,0x64,0x12,0x20]
// DIS: stb,ma %r4,0(%r3)
	sth,o %r4,0(%r3)
// CHECK: sth,ma %r4,0(%r3)
// CHECK-SAME: encoding: [0x0c,0x64,0x12,0x60]
// DIS: sth,ma %r4,0(%r3)
	ldw,o 0(%sr1,%r3),%r4
// CHECK: ldw,ma 0(%sr1,%r3), %r4
// CHECK-SAME: encoding: [0x0c,0x60,0x50,0xa4]
// DIS: ldw,ma 0(%sr1,%r3), %r4
	fldw,o 0(%r3),%fr4
// CHECK: fldw,ma 0(%r3), %fr4L
// CHECK-SAME: encoding: [0x24,0x60,0x10,0x24]
// DIS: fldw,ma 0(%r3), %fr4L
	fldd,o 0(%r3),%fr4
// CHECK: fldd,ma 0(%r3), %fr4
// CHECK-SAME: encoding: [0x2c,0x60,0x10,0x24]
// DIS: fldd,ma 0(%r3), %fr4
	fstw,o %fr4,0(%r3)
// CHECK: fstw,ma %fr4L, 0(%r3)
// CHECK-SAME: encoding: [0x24,0x60,0x12,0x24]
// DIS: fstw,ma %fr4L, 0(%r3)
	fstd,o %fr4,0(%r3)
// CHECK: fstd,ma %fr4, 0(%r3)
// CHECK-SAME: encoding: [0x2c,0x60,0x12,0x24]
// DIS: fstd,ma %fr4, 0(%r3)
	ldwa,o 0(%r3),%r4
// CHECK: ldwa,ma 0(%r3), %r4
// CHECK-SAME: encoding: [0x0c,0x60,0x11,0xa4]
// DIS: ldwa,ma 0(%r3), %r4
	stwa,o %r4,0(%r3)
// CHECK: stwa,ma %r4, 0(%r3)
// CHECK-SAME: encoding: [0x0c,0x64,0x13,0xa0]
// DIS: stwa,ma %r4, 0(%r3)
	ldw,o,sl 0(%r3),%r4
// CHECK: ldw,ma,sl 0(%r3), %r4
// CHECK-SAME: encoding: [0x0c,0x60,0x18,0xa4]
// DIS: ldw,ma,sl 0(%r3), %r4

.ifdef ERR
// ERR: :[[@LINE+1]]:8: error: the ,o completer takes a displacement of 0
	ldw,o 4(%r3),%r4
// ERR: :[[@LINE+1]]:12: error: the ,o completer takes a displacement of 0
	stw,o %r4,-4(%r3)
// ERR: :[[@LINE+1]]:8: error: the ,o completer takes a displacement of 0
	ldw,o %r5(%r3),%r4
.endif
