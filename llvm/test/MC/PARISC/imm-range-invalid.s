// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW --implicit-check-not=error:
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE --implicit-check-not=error:

// An immediate that does not fit its field is an error, as it is for GNU as;
// the encoder would otherwise keep its low bits and assemble another value.
// The in-range extremes still assemble.

// Wide mode gives the long loads and stores, and ldo, a 16-bit displacement.
	ldw -8192(%r3),%r4
	ldw 8191(%r3),%r4
	ldw 8192(%r3),%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	ldw -8193(%r3),%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	stb %r4,16384(%r3)
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	ldo 8192(%r3),%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	ldi 8192,%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	ldw -32768(%r3),%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	sth %r4,32767(%r3)
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	ldw 32768(%r3),%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
// WIDE: [[@LINE-2]]:2: error: immediate must be an integer in the range [-32768, 32767]
	ldo -32769(%r3),%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
// WIDE: [[@LINE-2]]:2: error: immediate must be an integer in the range [-32768, 32767]
// A space register leaves the displacement 14 bits, and the field holds only
// the first four.  Wide mode has no room for one; memory-operand-invalid.s
// checks that.
	ldw 8191(%sr1,%r3),%r4
// WIDE: [[@LINE-1]]:2: error: a long displacement takes no space register in wide mode
	stw %r4,-8193(%sr1,%r3)
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
// WIDE: [[@LINE-2]]:2: error: a long displacement takes no space register in wide mode
	ldb 100(%sr4,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: a long displacement takes only %sr0-%sr3

	addi -1024,%r3,%r4
	addi 1023,%r3,%r4
	addi 1024,%r3,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-1024, 1023]
	subi 2048,%r3,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-1024, 1023]
	cmpiclr,= -1025,%r3,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-1024, 1023]

	ldws -16(%r3),%r4
	ldws 15(%r3),%r4
	ldws 16(%r3),%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]
	fldws -17(%r3),%fr4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]
	fstds %fr4,16(%r3)
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]
// The base-modify forms take PA 2.0's long form here, as GNU as does, but
// not when spelled short.
	fldw,ma 16(%r3),%fr4
	fstw,mb %fr4,-20(%r3)
	fldws,ma 16(%r3),%fr4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]
	fstws,mb %fr4,-17(%r3)
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]
	depwi 16,31,4,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]
	addib,= 16,%r3,.
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]

	extrw,u %r3,31,32,%r4
	extrw,u %r3,32,4,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [0, 31]
	extrw,s %r3,31,33,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [1, 32]
	depw %r3,32,4,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [0, 31]
	depw %r3,31,0,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [1, 32]

	extrd,u %r3,63,64,%r4
	extrd,u %r3,64,4,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [0, 63]
	depd %r3,63,65,%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [1, 64]
	mtsp %r4,7
	mtsp %r4,8
// CHECK: [[@LINE-1]]:2: error: space register must be in the range %sr0-%sr7

// A doubleword displacement past the short form must be a multiple of 8: the
// low three bits of its field are the modify flags and the fldd bit.
	ldd 104(%r3),%r4
	ldd 8184(%r3),%r4
	std,mb %r4,-8192(%r3)
	ldd 100(%r3),%r4
// CHECK: [[@LINE-1]]:2: error: displacement must be a multiple of 8
	ldd,ma 20(%r3),%r4
// CHECK: [[@LINE-1]]:2: error: displacement must be a multiple of 8
	std %r4,-98(%r3)
// CHECK: [[@LINE-1]]:2: error: displacement must be a multiple of 8
	ldd 8192(%r3),%r4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8184]
	std %r4,32768(%r3)
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8184]
// WIDE: [[@LINE-2]]:2: error: immediate must be an integer in the range [-32768, 32760]

// So must fldd's and fstd's, and fldw's and fstw's a multiple of 4.  The
// explicitly short spelling does not reach for the long form.
	fldd 8184(%r3),%fr4
	fstw %fr4,-8192(%r3)
	fldd 20(%r3),%fr4
// CHECK: [[@LINE-1]]:2: error: displacement must be a multiple of 8
	fstw %fr4,18(%r3)
// CHECK: [[@LINE-1]]:2: error: displacement must be a multiple of 4
	fldw 8192(%r3),%fr4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8188]
	fldw 32768(%r3),%fr4
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8188]
// WIDE: [[@LINE-2]]:2: error: immediate must be an integer in the range [-32768, 32764]
	fstd %fr4,-32776(%r3)
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8184]
// WIDE: [[@LINE-2]]:2: error: immediate must be an integer in the range [-32768, 32760]
	fldds 64(%r3),%fr4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-16, 15]

// ldwm takes any displacement, but PA 2.0's ldw and stw with base modify, for
// the sense ldwm does not have, a multiple of 4.
	ldw,ma 66(%r3),%r4
	ldw,mb 66(%r3),%r4
// CHECK: [[@LINE-1]]:2: error: displacement must be a multiple of 4
	stw,ma %r4,-66(%r3)
// CHECK: [[@LINE-1]]:2: error: displacement must be a multiple of 4
	stw,mb %r4,8192(%r3)
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8188]
	stw,mb %r4,32768(%r3)
// NARROW: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8188]
// WIDE: [[@LINE-2]]:2: error: immediate must be an integer in the range [-32768, 32764]

// ldwm and stwm by those names take 14 bits even in wide mode, as GNU as has
// it, and a long displacement only the first four space registers.
	ldwm 8192(%r3),%r4
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	stwm %r4,-8193(%sr1,%r3)
// CHECK: [[@LINE-1]]:2: error: immediate must be an integer in the range [-8192, 8191]
	stwm %r4,8(%sr4,%r3)
// CHECK: [[@LINE-1]]:2: error: a long displacement takes only %sr0-%sr3

// The space field of the short loads and stores, the indexed forms and the
// data-side cache and TLB operations is two bits, so %sr4-%sr7 would come
// out as %sr0-%sr3.  The instruction side has all three bits.
	fldw,ma 8(%sr4,%r3),%fr4
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	fldw 8(%sr5,%r3),%fr4
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	ldw 8(%sr4,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	ldw,ma 8(%sr4,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	stw %r4,8(%sr6,%r3)
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	ldcw 0(%sr4,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	ldb 8(%sr7,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	ldwx %r5(%sr4,%r3),%r4
// CHECK: [[@LINE-1]]:2: error: this form takes only %sr0-%sr3
	fdc %r1(%sr4,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	fdc,m %r1(%sr5,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	pdc %r1(%sr6,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	fdce %r1(%sr7,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	lpa %r1(%sr4,%r3),%r5
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	lci %r1(%sr4,%r3),%r5
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	idtlba %r1,(%sr4,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	idtlbp %r1,(%sr4,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	pdtlb %r1(%sr4,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	pdtlbe %r1(%sr4,%r3)
// CHECK: [[@LINE-1]]:2: error: the data-side forms take only %sr0-%sr3
	fdc %r1(%sr3,%r3)
	fic %r1(%sr4,%r3)
	fice %r1(%sr5,%r3)
	iitlba %r1,(%sr4,%r3)
	iitlbp %r1,(%sr6,%r3)
	pitlb %r1(%sr7,%r3)
	pitlbe %r1(%sr4,%r3)

// diag's operand is 26 bits, unsigned.
	diag 0x4000000
// CHECK: [[@LINE-1]]:7: error: immediate must be an integer in the range [0, 67108863]
	diag -1
// CHECK: [[@LINE-1]]:7: error: immediate must be an integer in the range [0, 67108863]
