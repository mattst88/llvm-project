// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// The one-source FP operations in the quad format.  No processor implements
// them; the kernel emulates them.  The encodings are GNU as's.

fcpy,quad %fr5,%fr10
// CHECK: fcpy,quad %fr5, %fr10 ; encoding: [0x30,0xa0,0x58,0x0a]
// DIS: 30 a0 58 0a fcpy,quad %fr5, %fr10
fabs,quad %fr5,%fr10
// CHECK: fabs,quad %fr5, %fr10 ; encoding: [0x30,0xa0,0x78,0x0a]
// DIS: 30 a0 78 0a fabs,quad %fr5, %fr10
fsqrt,quad %fr6,%fr12
// CHECK: fsqrt,quad %fr6, %fr12 ; encoding: [0x30,0xc0,0x98,0x0c]
// DIS: 30 c0 98 0c fsqrt,quad %fr6, %fr12
frnd,quad %fr7,%fr14
// CHECK: frnd,quad %fr7, %fr14 ; encoding: [0x30,0xe0,0xb8,0x0e]
// DIS: 30 e0 b8 0e frnd,quad %fr7, %fr14
fneg,quad %fr8,%fr16
// CHECK: fneg,quad %fr8, %fr16 ; encoding: [0x31,0x00,0xd8,0x10]
// DIS: 31 00 d8 10 fneg,quad %fr8, %fr16
fnegabs,quad %fr9,%fr31
// CHECK: fnegabs,quad %fr9, %fr31 ; encoding: [0x31,0x20,0xf8,0x1f]
// DIS: 31 20 f8 1f fnegabs,quad %fr9, %fr31

// And the two-source ones.
fadd,quad %fr4,%fr8,%fr12
// CHECK: fadd,quad %fr4, %fr8, %fr12 ; encoding: [0x30,0x88,0x1e,0x0c]
// DIS: 30 88 1e 0c fadd,quad %fr4, %fr8, %fr12
fsub,quad %fr4,%fr8,%fr12
// CHECK: fsub,quad %fr4, %fr8, %fr12 ; encoding: [0x30,0x88,0x3e,0x0c]
// DIS: 30 88 3e 0c fsub,quad %fr4, %fr8, %fr12
fmpy,quad %fr4,%fr8,%fr12
// CHECK: fmpy,quad %fr4, %fr8, %fr12 ; encoding: [0x30,0x88,0x5e,0x0c]
// DIS: 30 88 5e 0c fmpy,quad %fr4, %fr8, %fr12
fdiv,quad %fr4,%fr8,%fr12
// CHECK: fdiv,quad %fr4, %fr8, %fr12 ; encoding: [0x30,0x88,0x7e,0x0c]
// DIS: 30 88 7e 0c fdiv,quad %fr4, %fr8, %fr12
frem,quad %fr4,%fr8,%fr12
// CHECK: frem,quad %fr4, %fr8, %fr12 ; encoding: [0x30,0x88,0x9e,0x0c]
// DIS: 30 88 9e 0c frem,quad %fr4, %fr8, %fr12

// fcmp in quad, which has no 0x0e form.
fcmp,quad,false? %fr4,%fr0
// CHECK: fcmp,quad,false? %fr4, %fr0 ; encoding: [0x30,0x80,0x1c,0x00]
// DIS: 30 80 1c 00 fcmp,quad,false? %fr4, %fr0
fcmp,quad,= %fr8,%fr28
// CHECK: fcmp,quad,= %fr8, %fr28 ; encoding: [0x31,0x1c,0x1c,0x04]
// DIS: 31 1c 1c 04 fcmp,quad,= %fr8, %fr28
fcmp,quad,!<=> %fr7,%fr21
// CHECK: fcmp,quad,!<=> %fr7, %fr21 ; encoding: [0x30,0xf5,0x1c,0x03]
// DIS: 30 f5 1c 03 fcmp,quad,!<=> %fr7, %fr21
fcmp,quad,!?= %fr28,%fr8
// CHECK: fcmp,quad,!?= %fr28, %fr8 ; encoding: [0x33,0x88,0x1c,0x18]
// DIS: 33 88 1c 18 fcmp,quad,!?= %fr28, %fr8
fcmp,quad,true %fr31,%fr1
// CHECK: fcmp,quad,true %fr31, %fr1 ; encoding: [0x33,0xe1,0x1c,0x1f]
// DIS: 33 e1 1c 1f fcmp,quad,true %fr31, %fr1
