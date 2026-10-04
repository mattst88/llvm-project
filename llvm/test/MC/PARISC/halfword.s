// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// PA 2.0's halfword operations.  Every encoding here is GNU as's.
	hadd %r1,%r2,%r3
// CHECK: hadd %r1, %r2, %r3 ; encoding: [0x08,0x41,0x03,0xc3]
// DIS: hadd %r1, %r2, %r3
	hadd,ss %r1,%r2,%r3
// CHECK: hadd,ss %r1, %r2, %r3 ; encoding: [0x08,0x41,0x03,0x43]
// DIS: hadd,ss %r1, %r2, %r3
	hadd,us %r1,%r2,%r3
// CHECK: hadd,us %r1, %r2, %r3 ; encoding: [0x08,0x41,0x03,0x03]
// DIS: hadd,us %r1, %r2, %r3
	hsub %r1,%r2,%r3
// CHECK: hsub %r1, %r2, %r3 ; encoding: [0x08,0x41,0x01,0xc3]
// DIS: hsub %r1, %r2, %r3
	hsub,ss %r1,%r2,%r3
// CHECK: hsub,ss %r1, %r2, %r3 ; encoding: [0x08,0x41,0x01,0x43]
// DIS: hsub,ss %r1, %r2, %r3
	hsub,us %r1,%r2,%r3
// CHECK: hsub,us %r1, %r2, %r3 ; encoding: [0x08,0x41,0x01,0x03]
// DIS: hsub,us %r1, %r2, %r3
	havg %r1,%r2,%r3
// CHECK: havg %r1, %r2, %r3 ; encoding: [0x08,0x41,0x02,0xc3]
// DIS: havg %r1, %r2, %r3
	hshl %r1,3,%r3
// CHECK: hshl %r1, 3, %r3 ; encoding: [0xf8,0x01,0x88,0xc3]
// DIS: hshl %r1, 3, %r3
	hshl %r31,15,%r3
// CHECK: hshl %r31, 15, %r3 ; encoding: [0xf8,0x1f,0x8b,0xc3]
// DIS: hshl %r31, 15, %r3
	hshr %r1,3,%r3
// CHECK: hshr,s %r1, 3, %r3 ; encoding: [0xf8,0x20,0xcc,0xc3]
// DIS: hshr,s %r1, 3, %r3
	hshr,u %r1,3,%r3
// CHECK: hshr,u %r1, 3, %r3 ; encoding: [0xf8,0x20,0xc8,0xc3]
// DIS: hshr,u %r1, 3, %r3
	hshr,s %r1,0,%r3
// CHECK: hshr,s %r1, 0, %r3 ; encoding: [0xf8,0x20,0xcc,0x03]
// DIS: hshr,s %r1, 0, %r3
	hshladd %r1,2,%r2,%r3
// CHECK: hshladd %r1, 2, %r2, %r3 ; encoding: [0x08,0x41,0x07,0x83]
// DIS: hshladd %r1, 2, %r2, %r3
	hshradd %r1,3,%r2,%r3
// CHECK: hshradd %r1, 3, %r2, %r3 ; encoding: [0x08,0x41,0x05,0xc3]
// DIS: hshradd %r1, 3, %r2, %r3
	mixh,l %r1,%r2,%r3
// CHECK: mixh,l %r1, %r2, %r3 ; encoding: [0xf8,0x41,0x84,0x03]
// DIS: mixh,l %r1, %r2, %r3
	mixh,r %r1,%r2,%r3
// CHECK: mixh,r %r1, %r2, %r3 ; encoding: [0xf8,0x41,0xc4,0x03]
// DIS: mixh,r %r1, %r2, %r3
	mixw,l %r1,%r2,%r3
// CHECK: mixw,l %r1, %r2, %r3 ; encoding: [0xf8,0x41,0x80,0x03]
// DIS: mixw,l %r1, %r2, %r3
	mixw,r %r1,%r2,%r3
// CHECK: mixw,r %r1, %r2, %r3 ; encoding: [0xf8,0x41,0xc0,0x03]
// DIS: mixw,r %r1, %r2, %r3
	permh,0123 %r1,%r3
// CHECK: permh,0123 %r1, %r3 ; encoding: [0xf8,0x21,0x06,0xc3]
// DIS: permh,0123 %r1, %r3
	permh,3210 %r1,%r3
// CHECK: permh,3210 %r1, %r3 ; encoding: [0xf8,0x21,0x69,0x03]
// DIS: permh,3210 %r1, %r3
	permh,1302 %r9,%r28
// CHECK: permh,1302 %r9, %r28 ; encoding: [0xf9,0x29,0x2c,0x9c]
// DIS: permh,1302 %r9, %r28

.ifdef ERR
// ERR: [[@LINE+1]]:2: error: shift amount must be 1..3
	hshladd %r1,0,%r2,%r3
// ERR: [[@LINE+1]]:2: error: shift amount must be 0..15
	hshl %r1,16,%r3
// ERR: [[@LINE+1]]:2: error: expected four halfword selectors 0..3 after permh,
	permh,0124 %r1,%r3
.endif
