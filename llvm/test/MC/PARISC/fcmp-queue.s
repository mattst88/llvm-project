// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS
// RUN: not llvm-mc -triple=hppa64-unknown-linux-gnu --defsym ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// PA 2.0's fcmp r1,r2,c compares into compare-queue bit c, 0 to 6, rather
// than C; the field holds c+1.  Every format and the 0x0e form take it, and
// every encoding here is GNU as's.

	.level 2.0
	fcmp,sgl,< %fr4,%fr5,0
// CHECK: fcmp,sgl,< %fr4L, %fr5L, 0 ; encoding: [0x30,0x85,0x24,0x09]
// DIS: fcmp,sgl,< %fr4L, %fr5L, 0
	fcmp,sgl,< %fr4,%fr5,6
// CHECK: fcmp,sgl,< %fr4L, %fr5L, 6 ; encoding: [0x30,0x85,0xe4,0x09]
// DIS: fcmp,sgl,< %fr4L, %fr5L, 6
	fcmp,dbl,< %fr4,%fr5,3
// CHECK: fcmp,dbl,< %fr4, %fr5, 3 ; encoding: [0x30,0x85,0x8c,0x09]
// DIS: fcmp,dbl,< %fr4, %fr5, 3
	fcmp,sgl,< %fr4R,%fr5L,3
// CHECK: fcmp,sgl,< %fr4R, %fr5L, 3 ; encoding: [0x38,0x85,0x84,0x89]
// DIS: fcmp,sgl,< %fr4R, %fr5L, 3
	fcmp,sgl,false? %fr31R,%fr0R,1
// CHECK: fcmp,sgl,false? %fr31R, %fr0R, 1 ; encoding: [0x3b,0xe0,0x54,0x80]
// DIS: fcmp,sgl,false? %fr31R, %fr0R, 1
	fcmp,quad,true %fr4,%fr5,2
// CHECK: fcmp,quad,true %fr4, %fr5, 2 ; encoding: [0x30,0x85,0x7c,0x1f]
// DIS: fcmp,quad,true %fr4, %fr5, 2
	fcmp,dbl,!?= %fr8,%fr27,5
// CHECK: fcmp,dbl,!?= %fr8, %fr27, 5 ; encoding: [0x31,0x1b,0xcc,0x18]
// DIS: fcmp,dbl,!?= %fr8, %fr27, 5
	fcmp,sgl,< %fr4,%fr5
// CHECK: fcmp,sgl,< %fr4L, %fr5L ; encoding: [0x30,0x85,0x04,0x09]
// DIS: fcmp,sgl,< %fr4L, %fr5L{{$}}

.ifdef ERR
// ERR: :[[@LINE+1]]:2: error: expected a compare-queue bit from 0 to 6
	fcmp,sgl,< %fr4,%fr5,7
// ERR: :[[@LINE+1]]:2: error: expected a compare-queue bit from 0 to 6
	fcmp,dbl,< %fr4,%fr5,-1
// ERR: :[[@LINE+1]]:2: error: expected a compare-queue bit from 0 to 6
	fcmp,sgl,< %fr4,%fr5,%r3
// ERR: :[[@LINE+1]]:2: error: expected 2 operands
	fcmp,sgl,< %fr4,%fr5,1,2
.endif
