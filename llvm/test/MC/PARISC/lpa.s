// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS

// lpa takes ,m to add the index to the base, as the cache flushes do.  The
// encodings are GNU as's.

lpa %r4(%sr1,%r5),%r6
// CHECK: lpa %r4(%sr1,%r5), %r6 ; encoding: [0x04,0xa4,0x53,0x46]
// DIS: 04 a4 53 46 lpa %r4(%sr1,%r5), %r6
lpa,m %r4(%sr1,%r5),%r6
// CHECK: lpa,m %r4(%sr1,%r5), %r6 ; encoding: [0x04,0xa4,0x53,0x66]
// DIS: 04 a4 53 66 lpa,m %r4(%sr1,%r5), %r6
lpa,m %r4(%r5),%r6
// CHECK: lpa,m %r4(%r5), %r6 ; encoding: [0x04,0xa4,0x13,0x66]
// DIS: 04 a4 13 66 lpa,m %r4(%r5), %r6
