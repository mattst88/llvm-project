// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s

// The doubleword compare-and-branch takes the whole condition field, as comb
// does: a star alone is never, and tr and the overflow and parity tests sit
// beside the comparisons.  Every encoding here is what
// hppa64-unknown-linux-gnu-as gives.

	cmpb,* %r4,%r5,-12
// CHECK: cmpb,* %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x1f,0xed]
	cmpb,*,n %r4,%r5,-12
// CHECK: cmpb,*,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x1f,0xef]
	cmpb,*= %r4,%r5,-12
// CHECK: cmpb,*= %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x3f,0xed]
	cmpb,*=,n %r4,%r5,-12
// CHECK: cmpb,*=,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x3f,0xef]
	cmpb,*< %r4,%r5,-12
// CHECK: cmpb,*< %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x5f,0xed]
	cmpb,*<,n %r4,%r5,-12
// CHECK: cmpb,*<,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x5f,0xef]
	cmpb,*<= %r4,%r5,-12
// CHECK: cmpb,*<= %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x7f,0xed]
	cmpb,*<=,n %r4,%r5,-12
// CHECK: cmpb,*<=,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x7f,0xef]
	cmpb,*<< %r4,%r5,-12
// CHECK: cmpb,*<< %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x9f,0xed]
	cmpb,*<<,n %r4,%r5,-12
// CHECK: cmpb,*<<,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0x9f,0xef]
	cmpb,*<<= %r4,%r5,-12
// CHECK: cmpb,*<<= %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0xbf,0xed]
	cmpb,*<<=,n %r4,%r5,-12
// CHECK: cmpb,*<<=,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0xbf,0xef]
	cmpb,*sv %r4,%r5,-12
// CHECK: cmpb,*sv %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0xdf,0xed]
	cmpb,*sv,n %r4,%r5,-12
// CHECK: cmpb,*sv,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0xdf,0xef]
	cmpb,*od %r4,%r5,-12
// CHECK: cmpb,*od %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0xff,0xed]
	cmpb,*od,n %r4,%r5,-12
// CHECK: cmpb,*od,n %r4, %r5, -12
// CHECK-SAME: encoding: [0x9c,0xa4,0xff,0xef]
	cmpb,*tr %r4,%r5,-12
// CHECK: cmpb,*tr %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x1f,0xed]
	cmpb,*tr,n %r4,%r5,-12
// CHECK: cmpb,*tr,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x1f,0xef]
	cmpb,*<> %r4,%r5,-12
// CHECK: cmpb,*<> %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x3f,0xed]
	cmpb,*<>,n %r4,%r5,-12
// CHECK: cmpb,*<>,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x3f,0xef]
	cmpb,*>= %r4,%r5,-12
// CHECK: cmpb,*>= %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x5f,0xed]
	cmpb,*>=,n %r4,%r5,-12
// CHECK: cmpb,*>=,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x5f,0xef]
	cmpb,*> %r4,%r5,-12
// CHECK: cmpb,*> %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x7f,0xed]
	cmpb,*>,n %r4,%r5,-12
// CHECK: cmpb,*>,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x7f,0xef]
	cmpb,*>>= %r4,%r5,-12
// CHECK: cmpb,*>>= %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x9f,0xed]
	cmpb,*>>=,n %r4,%r5,-12
// CHECK: cmpb,*>>=,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0x9f,0xef]
	cmpb,*>> %r4,%r5,-12
// CHECK: cmpb,*>> %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0xbf,0xed]
	cmpb,*>>,n %r4,%r5,-12
// CHECK: cmpb,*>>,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0xbf,0xef]
	cmpb,*nsv %r4,%r5,-12
// CHECK: cmpb,*nsv %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0xdf,0xed]
	cmpb,*nsv,n %r4,%r5,-12
// CHECK: cmpb,*nsv,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0xdf,0xef]
	cmpb,*ev %r4,%r5,-12
// CHECK: cmpb,*ev %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0xff,0xed]
	cmpb,*ev,n %r4,%r5,-12
// CHECK: cmpb,*ev,n %r4, %r5, -12
// CHECK-SAME: encoding: [0xbc,0xa4,0xff,0xef]
