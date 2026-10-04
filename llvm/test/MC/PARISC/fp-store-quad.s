// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// PA 1.x's quad stores, which the kernel emulates: fstqs with a five-bit
// displacement and fstqx with an index, each with its base-modify completers
// and a space register.  There are no quad loads, and no cache hints.  A
// numeric index is a register, and ,s,m is ,sm.  The encodings are GNU as's.

fstqs %fr4,-16(%r3)
// CHECK: fstqs %fr4, -16(%r3) ; encoding: [0x3c,0x61,0x12,0x04]
// DIS: 3c 61 12 04 fstqs %fr4, -16(%r3)
fstqs %fr31,15(%r3)
// CHECK: fstqs %fr31, 15(%r3) ; encoding: [0x3c,0x7e,0x12,0x1f]
// DIS: 3c 7e 12 1f fstqs %fr31, 15(%r3)
fstqs %fr4,-1(%sr3,%r30)
// CHECK: fstqs %fr4, -1(%sr3,%r30) ; encoding: [0x3f,0xdf,0xd2,0x04]
// DIS: 3f df d2 04 fstqs %fr4, -1(%sr3,%r30)
fstqs,ma %fr4,15(%r3)
// CHECK: fstqs,ma %fr4, 15(%r3) ; encoding: [0x3c,0x7e,0x12,0x24]
// DIS: 3c 7e 12 24 fstqs,ma %fr4, 15(%r3)
fstqs,ma %fr0,-16(%r3)
// CHECK: fstqs,ma %fr0, -16(%r3) ; encoding: [0x3c,0x61,0x12,0x20]
// DIS: 3c 61 12 20 fstqs,ma %fr0, -16(%r3)
fstqs,mb %fr4,-1(%sr3,%r30)
// CHECK: fstqs,mb %fr4, -1(%sr3,%r30) ; encoding: [0x3f,0xdf,0xf2,0x24]
// DIS: 3f df f2 24 fstqs,mb %fr4, -1(%sr3,%r30)
fstqs,mb %fr31,15(%r3)
// CHECK: fstqs,mb %fr31, 15(%r3) ; encoding: [0x3c,0x7e,0x32,0x3f]
// DIS: 3c 7e 32 3f fstqs,mb %fr31, 15(%r3)
fstqx %fr4,%r6(%r3)
// CHECK: fstqx %fr4, %r6(%r3) ; encoding: [0x3c,0x66,0x02,0x04]
// DIS: 3c 66 02 04 fstqx %fr4, %r6(%r3)
fstqx %fr31,%r0(%sr2,%r31)
// CHECK: fstqx %fr31, %r0(%sr2,%r31) ; encoding: [0x3f,0xe0,0x82,0x1f]
// DIS: 3f e0 82 1f fstqx %fr31, %r0(%sr2,%r31)
fstqx %fr4,31(%r3)
// CHECK: fstqx %fr4, %r31(%r3) ; encoding: [0x3c,0x7f,0x02,0x04]
// DIS: 3c 7f 02 04 fstqx %fr4, %r31(%r3)
fstqx,s %fr4,%r6(%r3)
// CHECK: fstqx,s %fr4, %r6(%r3) ; encoding: [0x3c,0x66,0x22,0x04]
// DIS: 3c 66 22 04 fstqx,s %fr4, %r6(%r3)
fstqx,m %fr0,%r0(%sr2,%r31)
// CHECK: fstqx,m %fr0, %r0(%sr2,%r31) ; encoding: [0x3f,0xe0,0x82,0x20]
// DIS: 3f e0 82 20 fstqx,m %fr0, %r0(%sr2,%r31)
fstqx,sm %fr4,%r6(%r3)
// CHECK: fstqx,sm %fr4, %r6(%r3) ; encoding: [0x3c,0x66,0x22,0x24]
// DIS: 3c 66 22 24 fstqx,sm %fr4, %r6(%r3)
fstqx,s,m %fr31,%r6(%r3)
// CHECK: fstqx,sm %fr31, %r6(%r3) ; encoding: [0x3c,0x66,0x22,0x3f]
// DIS: 3c 66 22 3f fstqx,sm %fr31, %r6(%r3)
