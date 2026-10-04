// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// The cache hints in bits 11:10 of the short and indexed loads and stores:
// ,sl on a load, ,co on ldcw, ,bc or ,sl on a store, written after any
// modify completer.  A plain ldw or stw with a hint takes the short form,
// which is the one with the field.  All expected bytes match GNU as
// byte-for-byte, narrow and wide.

// CHECK: ldw,sl 4(%r3), %r4 ; encoding: [0x0c,0x68,0x18,0x84]
	ldw,sl 4(%r3),%r4
// CHECK: ldw,sl 4(%sr1,%r3), %r4 ; encoding: [0x0c,0x68,0x58,0x84]
	ldw,sl 4(%sr1,%r3),%r4
// CHECK: ldw,ma,sl 4(%r3), %r4 ; encoding: [0x0c,0x68,0x18,0xa4]
	ldw,ma,sl 4(%r3),%r4
// CHECK: ldw,mb,sl -4(%r3), %r4 ; encoding: [0x0c,0x79,0x38,0xa4]
	ldws,mb,sl -4(%r3),%r4
// CHECK: ldh,sl 2(%r3), %r4 ; encoding: [0x0c,0x64,0x18,0x44]
	ldh,sl 2(%r3),%r4
// CHECK: ldb,sl 1(%r3), %r4 ; encoding: [0x0c,0x62,0x18,0x04]
	ldb,sl 1(%r3),%r4
// CHECK: ldd,sl 8(%r3), %r4 ; encoding: [0x0c,0x70,0x18,0xc4]
	ldd,sl 8(%r3),%r4
// CHECK: ldwx,sl %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x08,0x84]
	ldwx,sl %r5(%r3),%r4
// CHECK: ldwx,s,sl %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x28,0x84]
	ldwx,s,sl %r5(%r3),%r4
// CHECK: ldwx,sm,sl %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x28,0xa4]
	ldwx,sm,sl %r5(%r3),%r4
// CHECK: ldbx,m,sl %r5(%sr2,%r3), %r4 ; encoding: [0x0c,0x65,0x88,0x24]
	ldbx,m,sl %r5(%sr2,%r3),%r4
// CHECK: ldd,s,sl %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x28,0xc4]
	ldd,s,sl %r5(%r3),%r4
// CHECK: ldwax,sl %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x09,0x84]
	ldwax,sl %r5(%r3),%r4
// CHECK: ldwa,sl 4(%r3), %r4 ; encoding: [0x0c,0x68,0x19,0x84]
	ldwa,sl 4(%r3),%r4
// CHECK: ldcwx,co %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x05,0xc4]
	ldcwx,co %r5(%r3),%r4
// CHECK: ldcwx,sm,co %r5(%r3), %r4 ; encoding: [0x0c,0x65,0x25,0xe4]
	ldcwx,sm,co %r5(%r3),%r4
// CHECK: ldcw,mb,co -4(%r3), %r4 ; encoding: [0x0c,0x79,0x35,0xe4]
	ldcw,mb,co -4(%r3),%r4
// CHECK: stw,sl %r4, 4(%r3) ; encoding: [0x0c,0x64,0x1a,0x88]
	stw,sl %r4,4(%r3)
// CHECK: stw,bc %r4, 4(%r3) ; encoding: [0x0c,0x64,0x16,0x88]
	stw,bc %r4,4(%r3)
// CHECK: stw,ma,bc %r4, 4(%r3) ; encoding: [0x0c,0x64,0x16,0xa8]
	stws,ma,bc %r4,4(%r3)
// CHECK: sth,sl %r4, 2(%sr3,%r3) ; encoding: [0x0c,0x64,0xda,0x44]
	sth,sl %r4,2(%sr3,%r3)
// CHECK: stb,bc %r4, 1(%r3) ; encoding: [0x0c,0x64,0x16,0x02]
	stb,bc %r4,1(%r3)
// CHECK: std,bc %r4, 8(%r3) ; encoding: [0x0c,0x64,0x16,0xd0]
	std,bc %r4,8(%r3)
// CHECK: stwa,sl %r4, 4(%r3) ; encoding: [0x0c,0x64,0x1b,0x88]
	stwa,sl %r4,4(%r3)
// CHECK: stby,b,bc %r4, 0(%r3) ; encoding: [0x0c,0x64,0x17,0x00]
	stby,b,bc %r4,0(%r3)
// CHECK: stby,e,m,sl %r4, 0(%r3) ; encoding: [0x0c,0x64,0x3b,0x20]
	stby,e,m,sl %r4,0(%r3)
// CHECK: stdby,e,bc %r4, 0(%r3) ; encoding: [0x0c,0x64,0x37,0x40]
	stdby,e,bc %r4,0(%r3)
// CHECK: stw,ma,sl %r4, 4(%r3) ; encoding: [0x0c,0x64,0x1a,0xa8]
	stw,ma,sl %r4,4(%r3)
// CHECK: ldd,ma,sl 8(%r3), %r4 ; encoding: [0x0c,0x70,0x18,0xe4]
	ldd,ma,sl 8(%r3),%r4
// CHECK: std,mb,bc %r4, -8(%r3) ; encoding: [0x0c,0x64,0x36,0xf1]
	std,mb,bc %r4,-8(%r3)
// CHECK: ldcw,ma 4(%r3), %r4 ; encoding: [0x0c,0x68,0x11,0xe4]
	ldcws,ma 4(%r3),%r4

// The FP loads and stores take the same hints, after any completer, on the
// short and indexed forms.  These too match GNU as byte-for-byte, narrow and
// wide.
// CHECK: fldw,sl 4(%r26), %fr4L ; encoding: [0x27,0x48,0x18,0x04]
	fldw,sl 4(%r26),%fr4
// CHECK: fldw,sl 4(%r26), %fr4R ; encoding: [0x27,0x48,0x18,0x44]
	fldws,sl 4(%r26),%fr4R
// CHECK: fldw,ma,sl 4(%r26), %fr4L ; encoding: [0x27,0x48,0x18,0x24]
	fldw,ma,sl 4(%r26),%fr4
// CHECK: fldd,sl 8(%r26), %fr4 ; encoding: [0x2f,0x50,0x18,0x04]
	fldd,sl 8(%r26),%fr4
// CHECK: fldd,sl 8(%sr2,%r26), %fr4 ; encoding: [0x2f,0x50,0x98,0x04]
	fldd,sl 8(%sr2,%r26),%fr4
// CHECK: fldd,mb,sl 8(%r26), %fr4 ; encoding: [0x2f,0x50,0x38,0x24]
	fldd,mb,sl 8(%r26),%fr4
// CHECK: fstw,mb,bc %fr4L, 4(%r26) ; encoding: [0x27,0x48,0x36,0x24]
	fstws,mb,bc %fr4,4(%r26)
// CHECK: fstd,bc %fr4, 8(%r26) ; encoding: [0x2f,0x50,0x16,0x04]
	fstd,bc %fr4,8(%r26)
// CHECK: fstd,bc %fr4, -16(%sr3,%r26) ; encoding: [0x2f,0x41,0xd6,0x04]
	fstd,bc %fr4,-16(%sr3,%r26)
// CHECK: fldwx,sl %r25(%r26), %fr4L ; encoding: [0x27,0x59,0x08,0x04]
	fldw,sl %r25(%r26),%fr4
// CHECK: fldwx,s,sl %r25(%r26), %fr4L ; encoding: [0x27,0x59,0x28,0x04]
	fldw,s,sl %r25(%r26),%fr4
// CHECK: fldwx,s,sl %r25(%r26), %fr4L ; encoding: [0x27,0x59,0x28,0x04]
	fldwx,s,sl %r25(%r26),%fr4
// CHECK: fldwx,m,sl %r25(%r26), %fr4L ; encoding: [0x27,0x59,0x08,0x24]
	fldw,m,sl %r25(%r26),%fr4
// CHECK: fldwx,sm,sl %r25(%r26), %fr4L ; encoding: [0x27,0x59,0x28,0x24]
	fldw,s,m,sl %r25(%r26),%fr4
// CHECK: flddx,s,sl %r25(%r26), %fr5 ; encoding: [0x2f,0x59,0x28,0x05]
	fldd,s,sl %r25(%r26),%fr5
// CHECK: fstwx,bc %fr4L, %r25(%r26) ; encoding: [0x27,0x59,0x06,0x04]
	fstw,bc %fr4,%r25(%r26)
// CHECK: fstdx,sl %fr4, %r25(%r26) ; encoding: [0x2f,0x59,0x0a,0x04]
	fstd,sl %fr4,%r25(%r26)
// CHECK: fstdx,sm,sl %fr4, %r25(%sr1,%r26) ; encoding: [0x2f,0x59,0x6a,0x24]
	fstdx,sm,sl %fr4,%r25(%sr1,%r26)

.ifdef ERR
// ERR: [[@LINE+1]]:2: error: this instruction does not take ,bc
	ldw,bc 4(%r3),%r4
// ERR: [[@LINE+1]]:2: error: this instruction does not take ,sl
	ldcw,sl 0(%r3),%r4
// ERR: [[@LINE+1]]:2: error: this instruction does not take ,co
	stw,co %r4,4(%r3)
// ERR: [[@LINE+1]]:2: error: this instruction does not take ,bc
	ldwx,bc %r5(%r3),%r4
// ERR: [[@LINE+1]]:2: error: immediate must be an integer in the range [-16, 15]
	ldw,sl 16(%r3),%r4
// ERR: [[@LINE+1]]:2: error: immediate must be an integer in the range [-16, 15]
	ldw,ma,sl 64(%r3),%r4
// ERR: [[@LINE+1]]:2: error: this instruction does not take ,bc
	fldw,bc 4(%r26),%fr4
// ERR: [[@LINE+1]]:2: error: this instruction does not take ,co
	fstd,co %fr4,8(%r26)
// ERR: [[@LINE+1]]:2: error: this instruction does not take ,bc
	fldd,s,bc %r25(%r26),%fr4
// ERR: [[@LINE+1]]:2: error: a cache hint needs the short or indexed form, with a displacement that fits in five bits
	fldw,sl 16(%r26),%fr4
// ERR: [[@LINE+1]]:2: error: a cache hint needs the short or indexed form, with a displacement that fits in five bits
	fstd,bc %fr4,sym(%r26)
.endif
