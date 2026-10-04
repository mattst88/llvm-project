// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck --check-prefix=DIS %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck --check-prefix=ERR %s

// uxor, the unit exclusive or, with the unit conditions that test for a zero
// byte, halfword or word; glibc's string-fzb.h branches on uxor,sbz and
// uxor,nbz.  It has no carries, so GNU as refuses the carry conditions.
// Every encoding here is what hppa2.0-unknown-linux-gnu-as gives.

	uxor %r1,%r2,%r3
// CHECK: uxor %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x03,0x83]
// DIS: uxor %r1, %r2, %r3

	uxor,sbz %r1,%r2,%r3
// CHECK: uxor,sbz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x43,0x83]
// DIS: uxor,sbz %r1, %r2, %r3

	uxor,shz %r1,%r2,%r3
// CHECK: uxor,shz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x63,0x83]
// DIS: uxor,shz %r1, %r2, %r3

	uxor,swz %r1,%r2,%r3
// CHECK: uxor,swz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x23,0x83]
// DIS: uxor,swz %r1, %r2, %r3

	uxor,tr %r1,%r2,%r3
// CHECK: uxor,tr %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x13,0x83]
// DIS: uxor,tr %r1, %r2, %r3

	uxor,nbz %r1,%r2,%r3
// CHECK: uxor,nbz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x53,0x83]
// DIS: uxor,nbz %r1, %r2, %r3

	uxor,nhz %r1,%r2,%r3
// CHECK: uxor,nhz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x73,0x83]
// DIS: uxor,nhz %r1, %r2, %r3

	uxor,nwz %r1,%r2,%r3
// CHECK: uxor,nwz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x33,0x83]
// DIS: uxor,nwz %r1, %r2, %r3

	uxor,* %r1,%r2,%r3
// CHECK: uxor,* %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x03,0xa3]
// DIS: uxor,* %r1, %r2, %r3

	uxor,*sbz %r1,%r2,%r3
// CHECK: uxor,*sbz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x43,0xa3]
// DIS: uxor,*sbz %r1, %r2, %r3

	uxor,*shz %r1,%r2,%r3
// CHECK: uxor,*shz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x63,0xa3]
// DIS: uxor,*shz %r1, %r2, %r3

	uxor,*swz %r1,%r2,%r3
// CHECK: uxor,*swz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x23,0xa3]
// DIS: uxor,*swz %r1, %r2, %r3

	uxor,*tr %r1,%r2,%r3
// CHECK: uxor,*tr %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x13,0xa3]
// DIS: uxor,*tr %r1, %r2, %r3

	uxor,*nbz %r1,%r2,%r3
// CHECK: uxor,*nbz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x53,0xa3]
// DIS: uxor,*nbz %r1, %r2, %r3

	uxor,*nhz %r1,%r2,%r3
// CHECK: uxor,*nhz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x73,0xa3]
// DIS: uxor,*nhz %r1, %r2, %r3

	uxor,*nwz %r1,%r2,%r3
// CHECK: uxor,*nwz %r1, %r2, %r3
// CHECK-SAME: encoding: [0x08,0x41,0x33,0xa3]
// DIS: uxor,*nwz %r1, %r2, %r3


// The first source is the r-field [20:16], as for xor.
	uxor,nbz %r20,%r0,%r0
// CHECK: uxor,nbz %r20, %r0, %r0
// CHECK-SAME: encoding: [0x08,0x14,0x53,0x80]
// DIS: uxor,nbz %r20, %r0, %r0

.ifdef ERR
// ERR: :[[@LINE+1]]:6: error: invalid condition 'sdc'
uxor,sdc %r1,%r2,%r3
// ERR: :[[@LINE+1]]:6: error: invalid condition 'nhc'
uxor,nhc %r1,%r2,%r3
// ERR: :[[@LINE+1]]:6: error: invalid condition '='
uxor,= %r1,%r2,%r3
// ERR: :[[@LINE+1]]:7: error: invalid condition 'sbc'
uxor,*sbc %r1,%r2,%r3
.endif
