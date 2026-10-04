// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=DIS

// frem, the IEEE remainder, and frnd, round to an integral value, in both
// formats and in the 0x0e form a right half needs.  Every encoding here is
// GNU as's.
	frem,sgl %fr4,%fr5,%fr6
// CHECK: frem,sgl %fr4L, %fr5L, %fr6L ; encoding: [0x30,0x85,0x86,0x06]
// DIS: frem,sgl %fr4L, %fr5L, %fr6L
	frem,dbl %fr4,%fr5,%fr6
// CHECK: frem,dbl %fr4, %fr5, %fr6 ; encoding: [0x30,0x85,0x8e,0x06]
// DIS: frem,dbl %fr4, %fr5, %fr6
	frem,sgl %fr4R,%fr5,%fr6R
// CHECK: frem,sgl %fr4R, %fr5L, %fr6R ; encoding: [0x38,0x85,0x86,0xc6]
// DIS: frem,sgl %fr4R, %fr5L, %fr6R
	frnd,sgl %fr4,%fr5
// CHECK: frnd,sgl %fr4L, %fr5L ; encoding: [0x30,0x80,0xa0,0x05]
// DIS: frnd,sgl %fr4L, %fr5L
	frnd,dbl %fr4,%fr5
// CHECK: frnd,dbl %fr4, %fr5 ; encoding: [0x30,0x80,0xa8,0x05]
// DIS: frnd,dbl %fr4, %fr5
	frnd,sgl %fr4R,%fr5
// CHECK: frnd,sgl %fr4R, %fr5L ; encoding: [0x38,0x80,0xa0,0x85]
// DIS: frnd,sgl %fr4R, %fr5L
	frem,sgl %fr20,%fr21L,%fr22
// CHECK: frem,sgl %fr20L, %fr21L, %fr22L ; encoding: [0x32,0x95,0x86,0x16]
// DIS: frem,sgl %fr20L, %fr21L, %fr22L
