// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s

// Object-level encoding coverage for the instruction classes that the
// MCCodeEmitter migration moved to TableGen `bits<32> Inst` layouts but that
// the other MC tests do not pin: word/doubleword extract-deposit, the
// control- and space-register moves, and sync.  Every expected byte sequence
// was verified byte-for-byte against GNU as (hppa2.0-...-as).

// ---- Word extract / deposit (opcode 0x34/0x35, len = 32-len field) ----------
// CHECK: encoding: [0xd0,0x85,0x19,0x58]
	extru %r4,10,8,%r5
// CHECK: encoding: [0xd0,0x85,0x1d,0x58]
	extrs %r4,10,8,%r5
// CHECK: encoding: [0xd4,0xa4,0x0a,0xb8]
	zdep %r4,10,8,%r5
// CHECK: encoding: [0xd4,0xa4,0x0e,0xb8]
	depw %r4,10,8,%r5
// CHECK: encoding: [0xd4,0x8a,0x1e,0xb8]
	depwi 5,10,8,%r4
// zdepi is PA1.1's name for depwi,z.
// CHECK: depwi,z -1, 31, 5, %r3
// CHECK-SAME: encoding: [0xd4,0x7f,0x18,0x1b]
	zdepi -1,31,5,%r3
// CHECK: depwi,z 5, 20, 8, %r26
// CHECK-SAME: encoding: [0xd7,0x4a,0x19,0x78]
	zdepi 5,20,8,%r26
// CHECK: depwi,z,= 1, 0, 1, %r1
// CHECK-SAME: encoding: [0xd4,0x22,0x3b,0xff]
	zdepi,= 1,0,1,%r1

// ---- Doubleword extract (opcode 0x36, scattered 6-bit position/length) ------
// CHECK: encoding: [0xd8,0x85,0x08,0x9f]
	extrd,u %r4,36,1,%r5

// ---- Control-register moves (mtctl/mfctl, opcode 0x00) ----------------------
// CHECK: encoding: [0x01,0x65,0x18,0x40]
	mtctl %r5,%cr11
// CHECK: encoding: [0x01,0x60,0x08,0xa5]
	mfctl %cr11,%r5

// ---- Space-register moves (mtsp/mfsp, rotated 3-bit space selector) ---------
// CHECK: encoding: [0x00,0x05,0x98,0x20]
	mtsp %r5,%sr2
// CHECK: encoding: [0x00,0x00,0x84,0xa5]
	mfsp %sr2,%r5

// ---- System ----------------------------------------------------------------
// CHECK: encoding: [0x00,0x00,0x04,0x00]
	sync
// CHECK: encoding: [0x00,0x00,0x00,0x00]
	break 0,0
