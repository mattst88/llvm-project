// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu --defsym ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// mtsarcm, which gcc writes for a wide variable shift, and the PA2.0 branch
// target stack.  pushbts %r0 is pushnom and popbts 0 is clrbts, the names
// objdump gives those words.  The encodings are GNU as's in both modes.

	.level 2.0
	mtsarcm %r5
// CHECK: mtsarcm %r5
// CHECK-SAME: encoding: [0x01,0x65,0x18,0xc0]
// DIS: mtsarcm %r5
	mtsarcm %r31
// CHECK: mtsarcm %r31
// CHECK-SAME: encoding: [0x01,0x7f,0x18,0xc0]
// DIS: mtsarcm %r31
	popbts 4
// CHECK: popbts 4
// CHECK-SAME: encoding: [0xe8,0x00,0x40,0x25]
// DIS: popbts 4
	popbts 1
// CHECK: popbts 1
// CHECK-SAME: encoding: [0xe8,0x00,0x40,0x0d]
// DIS: popbts 1
	popbts 511
// CHECK: popbts 511
// CHECK-SAME: encoding: [0xe8,0x00,0x4f,0xfd]
// DIS: popbts 511
	clrbts
// CHECK: clrbts
// CHECK-SAME: encoding: [0xe8,0x00,0x40,0x05]
// DIS: clrbts
	pushbts %r5
// CHECK: pushbts %r5
// CHECK-SAME: encoding: [0xe8,0x05,0x40,0x01]
// DIS: pushbts %r5
	pushbts %r0
// CHECK: pushbts %r0
// CHECK-SAME: encoding: [0xe8,0x00,0x40,0x01]
// DIS: pushnom
	pushnom
// CHECK: pushnom
// CHECK-SAME: encoding: [0xe8,0x00,0x40,0x01]
// DIS: pushnom

// b,l,push is b,l with the return point also pushed: the 22-bit form, whose
// link is always %r2.
	b,l,push tgt,%r2
// CHECK: b,l,push tgt, %r2
// CHECK-SAME: encoding: [0xe8'A',A,0x80'A',A]
// CHECK-NEXT: fixup A - offset: 0, value: tgt, kind: FIXUP_PARISC_PCREL22F
// DIS: 24: b,l,push 0x38, %r2
	b,l,push,n tgt,%r2
// CHECK: b,l,push,n tgt, %r2
// CHECK-SAME: encoding: [0xe8'A',A,0x80'A',0x02'A']
// CHECK-NEXT: fixup A - offset: 0, value: tgt, kind: FIXUP_PARISC_PCREL22F
// DIS: 28: b,l,push,n 0x38, %r2
	b,l,push 8388604,%r2
// CHECK: b,l,push 8388604, %r2
// CHECK-SAME: encoding: [0xeb,0xff,0x9f,0xfc]
	b,l,push,n -8388608,%r2
// CHECK: b,l,push,n -8388608, %r2
// CHECK-SAME: encoding: [0xe8,0x00,0x80,0x03]
	nop
tgt:

.ifdef ERR
// ERR: :[[@LINE+1]]:2: error: popbts takes a count from 1 to 511
	popbts 0
// ERR: :[[@LINE+1]]:2: error: popbts takes a count from 1 to 511
	popbts 512
// ERR: :[[@LINE+1]]:2: error: pushnom takes no operands
	pushnom %r5
// ERR: :[[@LINE+1]]:2: error: expected: b,l,push target, %r2
	b,l,push tgt,%r31
// ERR: :[[@LINE+1]]:2: error: branch displacement must be in the range [-8388608, 8388604]
	b,l,push 8388608,%r2
.endif
