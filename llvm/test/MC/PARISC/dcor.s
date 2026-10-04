// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// dcor corrects a BCD add, and dcor,i is the intermediate form.  They take
// uaddcm's unit conditions.  Every encoding here is GNU as's.

	dcor %r4,%r5
// CHECK: dcor %r4, %r5 ; encoding: [0x08,0x80,0x0b,0x85]
// DIS: dcor %r4, %r5
	dcor,i %r4,%r5
// CHECK: dcor,i %r4, %r5 ; encoding: [0x08,0x80,0x0b,0xc5]
// DIS: dcor,i %r4, %r5
	dcor,sbz %r4,%r5
// CHECK: dcor,sbz %r4, %r5 ; encoding: [0x08,0x80,0x4b,0x85]
// DIS: dcor,sbz %r4, %r5
	dcor,shc %r4,%r5
// CHECK: dcor,shc %r4, %r5 ; encoding: [0x08,0x80,0xeb,0x85]
// DIS: dcor,shc %r4, %r5
	dcor,i,nhc %r4,%r5
// CHECK: dcor,i,nhc %r4, %r5 ; encoding: [0x08,0x80,0xfb,0xc5]
// DIS: dcor,i,nhc %r4, %r5
	dcor,* %r4,%r5
// CHECK: dcor,* %r4, %r5 ; encoding: [0x08,0x80,0x0b,0xa5]
// DIS: dcor,* %r4, %r5
	dcor,*sdc %r4,%r5
// CHECK: dcor,*sdc %r4, %r5 ; encoding: [0x08,0x80,0x8b,0xa5]
// DIS: dcor,*sdc %r4, %r5
	dcor,i,*tr %r4,%r5
// CHECK: dcor,i,*tr %r4, %r5 ; encoding: [0x08,0x80,0x1b,0xe5]
// DIS: dcor,i,*tr %r4, %r5

.ifdef ERR
// ERR: :[[@LINE+1]]:7: error: invalid condition 'uv'
	dcor,uv %r4,%r5
// ERR: :[[@LINE+1]]:7: error: invalid condition '='
	dcor,= %r4,%r5
// ERR: :[[@LINE+1]]:2: error: too few operands
	dcor %r4
.endif
