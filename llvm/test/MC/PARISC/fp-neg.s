// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS

// PA 2.0 fneg and fnegabs in both formats and in the 0x0e form a right half
// needs.  Every encoding here is GNU as's.
	fneg,sgl %fr4,%fr5
// CHECK: fneg,sgl %fr4L, %fr5L ; encoding: [0x30,0x80,0xc0,0x05]
// DIS: fneg,sgl %fr4L, %fr5L
	fneg,dbl %fr4,%fr5
// CHECK: fneg,dbl %fr4, %fr5 ; encoding: [0x30,0x80,0xc8,0x05]
// DIS: fneg,dbl %fr4, %fr5
	fneg,sgl %fr4R,%fr5
// CHECK: fneg,sgl %fr4R, %fr5L ; encoding: [0x38,0x80,0xc0,0x85]
// DIS: fneg,sgl %fr4R, %fr5L
	fneg,sgl %fr4,%fr5R
// CHECK: fneg,sgl %fr4L, %fr5R ; encoding: [0x38,0x80,0xc0,0x45]
// DIS: fneg,sgl %fr4L, %fr5R
	fnegabs,sgl %fr4,%fr5
// CHECK: fnegabs,sgl %fr4L, %fr5L ; encoding: [0x30,0x80,0xe0,0x05]
// DIS: fnegabs,sgl %fr4L, %fr5L
	fnegabs,dbl %fr4,%fr5
// CHECK: fnegabs,dbl %fr4, %fr5 ; encoding: [0x30,0x80,0xe8,0x05]
// DIS: fnegabs,dbl %fr4, %fr5
	fnegabs,sgl %fr4R,%fr5R
// CHECK: fnegabs,sgl %fr4R, %fr5R ; encoding: [0x38,0x80,0xe0,0xc5]
// DIS: fnegabs,sgl %fr4R, %fr5R
	fneg,dbl %fr31,%fr0
// CHECK: fneg,dbl %fr31, %fr0 ; encoding: [0x33,0xe0,0xc8,0x00]
// DIS: fneg,dbl %fr31, %fr0
