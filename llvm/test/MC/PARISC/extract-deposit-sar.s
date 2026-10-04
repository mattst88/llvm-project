// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s

// Extract and deposit at the position in %sar.  %sar is control register 11,
// not the number 11: these are the variable forms, with bit 11 clear and no
// position field, and the PA 1.1 names vextru, zvdep and the rest are the
// same instructions without the %sar operand.  vshd is shrpw by %sar.  Every
// encoding here is what hppa2.0-unknown-linux-gnu-as gives, and GNU as reads
// back each line as printed.

	extrw,u %r4,%sar,5,%r6
// CHECK: extrw,u %r4, %sar, 5, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x10,0x1b]
	extrw,s %r4,%sar,32,%r6
// CHECK: extrw,s %r4, %sar, 32, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x14,0x00]
	extrw,u,= %r4,%sar,1,%r6
// CHECK: extrw,u,= %r4, %sar, 1, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x30,0x1f]
	extrw,s,ev %r4,%sar,32,%r6
// CHECK: extrw,s,ev %r4, %sar, 32, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0xf4,0x00]
	extrw,u %r4,%cr11,5,%r6
// CHECK: extrw,u %r4, %sar, 5, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x10,0x1b]
	vextru %r4,5,%r6
// CHECK: extrw,u %r4, %sar, 5, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0x10,0x1b]
	vextrs,<> %r4,32,%r6
// CHECK: extrw,s,<> %r4, %sar, 32, %r6
// CHECK-SAME: encoding: [0xd0,0x86,0xb4,0x00]
	depw %r4,%sar,10,%r6
// CHECK: depw %r4, %sar, 10, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0x04,0x16]
	depw,z %r4,%sar,1,%r6
// CHECK: depw,z %r4, %sar, 1, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0x00,0x1f]
	depw,z,= %r4,%sar,32,%r6
// CHECK: depw,z,= %r4, %sar, 32, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0x20,0x00]
	depwi 15,%sar,1,%r6
// CHECK: depwi 15, %sar, 1, %r6
// CHECK-SAME: encoding: [0xd4,0xde,0x14,0x1f]
	depwi,z,<> -16,%sar,32,%r6
// CHECK: depwi,z,<> -16, %sar, 32, %r6
// CHECK-SAME: encoding: [0xd4,0xc1,0xb0,0x00]
	zvdep %r4,10,%r6
// CHECK: depw,z %r4, %sar, 10, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0x00,0x16]
	vdep %r4,10,%r6
// CHECK: depw %r4, %sar, 10, %r6
// CHECK-SAME: encoding: [0xd4,0xc4,0x04,0x16]
	zvdepi 5,10,%r6
// CHECK: depwi,z 5, %sar, 10, %r6
// CHECK-SAME: encoding: [0xd4,0xca,0x10,0x16]
	vdepi,od 5,10,%r6
// CHECK: depwi,od 5, %sar, 10, %r6
// CHECK-SAME: encoding: [0xd4,0xca,0x74,0x16]
	vshd %r4,%r5,%r6
// CHECK: shrpw %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x00,0x06]
	shrpw %r4,%r5,%sar,%r6
// CHECK: shrpw %r4, %r5, %sar, %r6
// CHECK-SAME: encoding: [0xd0,0xa4,0x00,0x06]

// DIS: 0: extrw,u %r4, %sar, 5, %r6
// DIS: 4: extrw,s %r4, %sar, 32, %r6
// DIS: 8: extrw,u,= %r4, %sar, 1, %r6
// DIS: c: extrw,s,ev %r4, %sar, 32, %r6
// DIS: 10: extrw,u %r4, %sar, 5, %r6
// DIS: 14: extrw,u %r4, %sar, 5, %r6
// DIS: 18: extrw,s,<> %r4, %sar, 32, %r6
// DIS: 1c: depw %r4, %sar, 10, %r6
// DIS: 20: depw,z %r4, %sar, 1, %r6
// DIS: 24: depw,z,= %r4, %sar, 32, %r6
// DIS: 28: depwi 15, %sar, 1, %r6
// DIS: 2c: depwi,z,<> -16, %sar, 32, %r6
// DIS: 30: depw,z %r4, %sar, 10, %r6
// DIS: 34: depw %r4, %sar, 10, %r6
// DIS: 38: depwi,z 5, %sar, 10, %r6
// DIS: 3c: depwi,od 5, %sar, 10, %r6
// DIS: 40: shrpw %r4, %r5, %sar, %r6
// DIS: 44: shrpw %r4, %r5, %sar, %r6
