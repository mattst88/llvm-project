// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// The short loads and stores with base modify, ldcw, and the FP loads and
// stores, short and long, keep a space register in [15:14].  The assembler
// dropped the FP ones' and the disassembler all of them.  Every encoding here
// is what hppa2.0-unknown-linux-gnu-as gives, and GNU as reads back each line
// as printed, under .level 2.0.

	.level 2.0
	ldw,mb 8(%sr1,%r2), %r3
// CHECK: ldw,mb 8(%sr1,%r2), %r3
// CHECK-SAME: encoding: [0x0c,0x50,0x70,0xa3]
	ldw,ma -8(%sr2,%r2), %r3
// CHECK: ldw,ma -8(%sr2,%r2), %r3
// CHECK-SAME: encoding: [0x0c,0x51,0x90,0xa3]
	stw,ma %r3, 8(%sr1,%r2)
// CHECK: stw,ma %r3, 8(%sr1,%r2)
// CHECK-SAME: encoding: [0x0c,0x43,0x52,0xb0]
	ldb,mb 1(%sr1,%r2), %r3
// CHECK: ldb,mb 1(%sr1,%r2), %r3
// CHECK-SAME: encoding: [0x0c,0x42,0x70,0x23]
	ldcw,co 4(%sr1,%r2), %r3
// CHECK: ldcw,co 4(%sr1,%r2), %r3
// CHECK-SAME: encoding: [0x0c,0x48,0x55,0xc3]
	ldcw 0(%sr2,%r20), %r3
// CHECK: ldcw 0(%sr2,%r20), %r3
// CHECK-SAME: encoding: [0x0e,0x80,0x91,0xc3]
	fldw,ma 4(%sr1,%r2), %fr4
// CHECK: fldw,ma 4(%sr1,%r2), %fr4L
// CHECK-SAME: encoding: [0x24,0x48,0x50,0x24]
	fldd,mb 8(%sr2,%r2), %fr4
// CHECK: fldd,mb 8(%sr2,%r2), %fr4
// CHECK-SAME: encoding: [0x2c,0x50,0xb0,0x24]
	fstw,mb %fr4, -4(%sr3,%r2)
// CHECK: fstw,mb %fr4L, -4(%sr3,%r2)
// CHECK-SAME: encoding: [0x24,0x59,0xf2,0x24]
	fstd,ma %fr4, 8(%sr1,%r2)
// CHECK: fstd,ma %fr4, 8(%sr1,%r2)
// CHECK-SAME: encoding: [0x2c,0x50,0x52,0x24]
	fldws 4(%sr1,%r2), %fr4
// CHECK: fldw 4(%sr1,%r2), %fr4L
// CHECK-SAME: encoding: [0x24,0x48,0x50,0x04]
	fstds %fr4, 8(%sr2,%r2)
// CHECK: fstd %fr4, 8(%sr2,%r2)
// CHECK-SAME: encoding: [0x2c,0x50,0x92,0x04]
	fldws,mb 4(%sr3,%r2), %fr5
// CHECK: fldw,mb 4(%sr3,%r2), %fr5L
// CHECK-SAME: encoding: [0x24,0x48,0xf0,0x25]
	fldw 1000(%sr1,%r2), %fr4
// CHECK: fldw 1000(%sr1,%r2), %fr4L
// CHECK-SAME: encoding: [0x5c,0x44,0x47,0xd0]
	fstw %fr5, -1000(%sr2,%r2)
// CHECK: fstw %fr5L, -1000(%sr2,%r2)
// CHECK-SAME: encoding: [0x7c,0x45,0xb8,0x31]
	fldd 1000(%sr3,%r2), %fr6
// CHECK: fldd 1000(%sr3,%r2), %fr6
// CHECK-SAME: encoding: [0x50,0x46,0xc7,0xd2]
	fstd %fr7, -8192(%sr1,%r2)
// CHECK: fstd %fr7, -8192(%sr1,%r2)
// CHECK-SAME: encoding: [0x70,0x47,0x40,0x03]
	fldws 12(%sr2,%r3), %fr8
// CHECK: fldw 12(%sr2,%r3), %fr8L
// CHECK-SAME: encoding: [0x24,0x78,0x90,0x08]
	fstds,mb %fr9, -16(%sr3,%r3)
// CHECK: fstd,mb %fr9, -16(%sr3,%r3)
// CHECK-SAME: encoding: [0x2c,0x61,0xf2,0x29]
	fldd,ma 8(%sr1,%r3), %fr10
// CHECK: fldd,ma 8(%sr1,%r3), %fr10
// CHECK-SAME: encoding: [0x2c,0x70,0x50,0x2a]
	fstw,ma %fr11, 4(%sr1,%r4)
// CHECK: fstw,ma %fr11L, 4(%sr1,%r4)
// CHECK-SAME: encoding: [0x24,0x88,0x52,0x2b]

// The long forms with base modify keep it there too.
	fldw,ma 1000(%sr1,%r3),%fr4
// CHECK: fldw,ma 1000(%sr1,%r3), %fr4L
// CHECK-SAME: encoding: [0x58,0x64,0x47,0xd0]
	fstd,mb %fr5,-1000(%sr2,%r3)
// CHECK: fstd,mb %fr5, -1000(%sr2,%r3)
// CHECK-SAME: encoding: [0x70,0x65,0xb8,0x3f]
	fstw,mb %fr5,-4096(%sr3,%r3)
// CHECK: fstw,mb %fr5L, -4096(%sr3,%r3)
// CHECK-SAME: encoding: [0x78,0x65,0xe0,0x05]
	fldd,ma 64(%sr1,%r3),%fr6
// CHECK: fldd,ma 64(%sr1,%r3), %fr6
// CHECK-SAME: encoding: [0x50,0x66,0x40,0x8a]

// ldd,ma/mb and std,ma/mb have the same long form, which the assembler did not
// take a space register on, and the disassembler read without one.
	ldd,ma -4976(%sr1,%r18),%r1
// CHECK: ldd,ma -4976(%sr1,%r18), %r1
// CHECK-SAME: encoding: [0x52,0x41,0x59,0x29]
	ldd,mb 4976(%sr2,%r18),%r1
// CHECK: ldd,mb 4976(%sr2,%r18), %r1
// CHECK-SAME: encoding: [0x52,0x41,0xa6,0xec]
	std,ma %r14,4272(%sr3,%r19)
// CHECK: std,ma %r14, 4272(%sr3,%r19)
// CHECK-SAME: encoding: [0x72,0x6e,0xe1,0x68]
	std,mb %r14,-8192(%sr1,%r19)
// CHECK: std,mb %r14, -8192(%sr1,%r19)
// CHECK-SAME: encoding: [0x72,0x6e,0x40,0x0d]

// DIS: 0: ldw,mb 8(%sr1,%r2), %r3
// DIS: 4: ldw,ma -8(%sr2,%r2), %r3
// DIS: 8: stw,ma %r3, 8(%sr1,%r2)
// DIS: c: ldb,mb 1(%sr1,%r2), %r3
// DIS: 10: ldcw,co 4(%sr1,%r2), %r3
// DIS: 14: ldcw 0(%sr2,%r20), %r3
// DIS: 18: fldw,ma 4(%sr1,%r2), %fr4L
// DIS: 1c: fldd,mb 8(%sr2,%r2), %fr4
// DIS: 20: fstw,mb %fr4L, -4(%sr3,%r2)
// DIS: 24: fstd,ma %fr4, 8(%sr1,%r2)
// DIS: 28: fldw 4(%sr1,%r2), %fr4L
// DIS: 2c: fstd %fr4, 8(%sr2,%r2)
// DIS: 30: fldw,mb 4(%sr3,%r2), %fr5L
// DIS: 34: fldw 1000(%sr1,%r2), %fr4L
// DIS: 38: fstw %fr5L, -1000(%sr2,%r2)
// DIS: 3c: fldd 1000(%sr3,%r2), %fr6
// DIS: 40: fstd %fr7, -8192(%sr1,%r2)
// DIS: 44: fldw 12(%sr2,%r3), %fr8L
// DIS: 48: fstd,mb %fr9, -16(%sr3,%r3)
// DIS: 4c: fldd,ma 8(%sr1,%r3), %fr10
// DIS: 50: fstw,ma %fr11L, 4(%sr1,%r4)
// DIS: 54: fldw,ma 1000(%sr1,%r3), %fr4L
// DIS: 58: fstd,mb %fr5, -1000(%sr2,%r3)
// DIS: 5c: fstw,mb %fr5L, -4096(%sr3,%r3)
// DIS: 60: fldd,ma 64(%sr1,%r3), %fr6
// DIS: 64: ldd,ma -4976(%sr1,%r18), %r1
// DIS: 68: ldd,mb 4976(%sr2,%r18), %r1
// DIS: 6c: std,ma %r14, 4272(%sr3,%r19)
// DIS: 70: std,mb %r14, -8192(%sr1,%r19)
