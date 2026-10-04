// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// bv x(b) branches to b plus x shifted left three, the way a jump table's
// index is scaled.  The index was dropped, and bv %r0(b) assembled instead.
// Every encoding here is what hppa2.0-unknown-linux-gnu-as gives.

	bv %r5(%r3)
// CHECK: bv %r5(%r3)
// CHECK-SAME: encoding: [0xe8,0x65,0xc0,0x00]
	bv,n %r5(%r3)
// CHECK: bv,n %r5(%r3)
// CHECK-SAME: encoding: [0xe8,0x65,0xc0,0x02]
	bv %r1(%r2)
// CHECK: bv %r1(%r2)
// CHECK-SAME: encoding: [0xe8,0x41,0xc0,0x00]
	bv,n %r1(%r2)
// CHECK: bv,n %r1(%r2)
// CHECK-SAME: encoding: [0xe8,0x41,0xc0,0x02]

// No index is %r0, or GNU as's 0.
	bv %r0(%r3)
// CHECK: bv %r0(%r3)
// CHECK-SAME: encoding: [0xe8,0x60,0xc0,0x00]
	bv 0(%r3)
// CHECK: bv %r0(%r3)
// CHECK-SAME: encoding: [0xe8,0x60,0xc0,0x00]
	bv,n (%r2)
// CHECK: bv,n %r0(%r2)
// CHECK-SAME: encoding: [0xe8,0x40,0xc0,0x02]

// DIS: 0: bv %r5(%r3)
// DIS-NEXT: 4: bv,n %r5(%r3)
// DIS-NEXT: 8: bv %r1(%r2)
// DIS-NEXT: c: bv,n %r1(%r2)
// DIS-NEXT: 10: bv %r0(%r3)
// DIS-NEXT: 14: bv %r0(%r3)
// DIS-NEXT: 18: bv,n %r0(%r2)
