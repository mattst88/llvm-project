// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s

// The compare-and-branch and add-and-branch condition field, all eight values
// in both senses, including the ones no operator names: never (no completer),
// tr, and the overflow and parity tests.  A lone ,n nullifies the never
// condition.  Every encoding here is what hppa2.0-unknown-linux-gnu-as gives.

	comb %r4,%r5,-12
// CHECK: cmpb %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0x1f,0xed]
	comb,n %r4,%r5,-12
// CHECK: cmpb,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0x1f,0xef]
	comb,sv %r4,%r5,-12
// CHECK: cmpb,sv %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0xdf,0xed]
	comb,od,n %r4,%r5,-12
// CHECK: cmpb,od,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0xff,0xef]
	comb,tr %r4,%r5,-12
// CHECK: cmpb,tr %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0x1f,0xed]
	comb,nsv,n %r4,%r5,-12
// CHECK: cmpb,nsv,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0xdf,0xef]
	comb,ev %r4,%r5,-12
// CHECK: cmpb,ev %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0xff,0xed]
	comb,= %r4,%r5,-12
// CHECK: cmpb,= %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0x3f,0xed]
	comb,>> %r4,%r5,-12
// CHECK: cmpb,>> %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0xbf,0xed]
	cmpb %r4,%r5,-12
// CHECK: cmpb %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0x1f,0xed]
	cmpb,n %r4,%r5,-12
// CHECK: cmpb,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0x1f,0xef]
	cmpb,sv %r4,%r5,-12
// CHECK: cmpb,sv %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0xdf,0xed]
	cmpb,od,n %r4,%r5,-12
// CHECK: cmpb,od,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0xff,0xef]
	cmpb,tr %r4,%r5,-12
// CHECK: cmpb,tr %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0x1f,0xed]
	cmpb,nsv,n %r4,%r5,-12
// CHECK: cmpb,nsv,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0xdf,0xef]
	cmpb,ev %r4,%r5,-12
// CHECK: cmpb,ev %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0xff,0xed]
	cmpb,= %r4,%r5,-12
// CHECK: cmpb,= %r4, %r5, -12
// CHECK-SAME: encoding: [0x80,0xa4,0x3f,0xed]
	cmpb,>> %r4,%r5,-12
// CHECK: cmpb,>> %r4, %r5, -12
// CHECK-SAME: encoding: [0x88,0xa4,0xbf,0xed]
	cmpib 7,%r5,20
// CHECK: cmpib 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0x00,0x28]
	cmpib,n 7,%r5,20
// CHECK: cmpib,n 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0x00,0x2a]
	cmpib,sv 7,%r5,20
// CHECK: cmpib,sv 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0xc0,0x28]
	cmpib,od,n 7,%r5,20
// CHECK: cmpib,od,n 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0xe0,0x2a]
	cmpib,tr 7,%r5,20
// CHECK: cmpib,tr 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0x00,0x28]
	cmpib,nsv,n 7,%r5,20
// CHECK: cmpib,nsv,n 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0xc0,0x2a]
	cmpib,ev 7,%r5,20
// CHECK: cmpib,ev 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0xe0,0x28]
	cmpib,< 7,%r5,20
// CHECK: cmpib,< 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0x40,0x28]
	cmpib,<> 7,%r5,20
// CHECK: cmpib,<> 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0x20,0x28]
	comib 7,%r5,20
// CHECK: cmpib 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0x00,0x28]
	comib,n 7,%r5,20
// CHECK: cmpib,n 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0x00,0x2a]
	comib,sv 7,%r5,20
// CHECK: cmpib,sv 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0xc0,0x28]
	comib,od,n 7,%r5,20
// CHECK: cmpib,od,n 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0xe0,0x2a]
	comib,tr 7,%r5,20
// CHECK: cmpib,tr 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0x00,0x28]
	comib,nsv,n 7,%r5,20
// CHECK: cmpib,nsv,n 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0xc0,0x2a]
	comib,ev 7,%r5,20
// CHECK: cmpib,ev 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0xe0,0x28]
	comib,< 7,%r5,20
// CHECK: cmpib,< 7, %r5, 20
// CHECK-SAME: encoding: [0x84,0xae,0x40,0x28]
	comib,<> 7,%r5,20
// CHECK: cmpib,<> 7, %r5, 20
// CHECK-SAME: encoding: [0x8c,0xae,0x20,0x28]
	addib 7,%r5,20
// CHECK: addib 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0x00,0x28]
	addib,n 7,%r5,20
// CHECK: addib,n 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0x00,0x2a]
	addib,sv 7,%r5,20
// CHECK: addib,sv 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0xc0,0x28]
	addib,od,n 7,%r5,20
// CHECK: addib,od,n 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0xe0,0x2a]
	addib,tr 7,%r5,20
// CHECK: addib,tr 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0x00,0x28]
	addib,nsv,n 7,%r5,20
// CHECK: addib,nsv,n 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0xc0,0x2a]
	addib,ev 7,%r5,20
// CHECK: addib,ev 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0xe0,0x28]
	addib,< 7,%r5,20
// CHECK: addib,< 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0x40,0x28]
	addib,<> 7,%r5,20
// CHECK: addib,<> 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0x20,0x28]
	addib,znv -1,%r5,20
// CHECK: addib,znv -1, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xbf,0xa0,0x28]
	addib,vnz,n -1,%r5,20
// CHECK: addib,vnz,n -1, %r5, 20
// CHECK-SAME: encoding: [0xac,0xbf,0xa0,0x2a]
	addib,nuv 1,%r5,20
// CHECK: addib,nuv 1, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xa2,0x80,0x28]
