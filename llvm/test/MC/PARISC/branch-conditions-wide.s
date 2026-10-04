// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s

// The wide ABI knows addib's overflow and parity fields only by the
// doubleword conditions PA 2.0 gave them, so they print that way.  Every
// encoding here is what hppa64-unknown-linux-gnu-as gives.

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
	addib 7,%r5,20
// CHECK: addib 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0x00,0x28]
	addib,n 7,%r5,20
// CHECK: addib,n 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0x00,0x2a]
	addib,tr 7,%r5,20
// CHECK: addib,tr 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0x00,0x28]
	addib,*= 7,%r5,20
// CHECK: addib,*= 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0xa0,0x28]
	addib,*<,n 7,%r5,20
// CHECK: addib,*<,n 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0xc0,0x2a]
	addib,*<= 7,%r5,20
// CHECK: addib,*<= 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0xe0,0x28]
	addib,*<> 7,%r5,20
// CHECK: addib,*<> 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0xa0,0x28]
	addib,*>=,n 7,%r5,20
// CHECK: addib,*>=,n 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0xc0,0x2a]
	addib,*> 7,%r5,20
// CHECK: addib,*> 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0xe0,0x28]
	addib,tr 7,%r5,20
// CHECK: addib,tr 7, %r5, 20
// CHECK-SAME: encoding: [0xac,0xae,0x00,0x28]
	addib,n 7,%r5,20
// CHECK: addib,n 7, %r5, 20
// CHECK-SAME: encoding: [0xa4,0xae,0x00,0x2a]
