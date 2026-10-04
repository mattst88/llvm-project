// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -filetype=obj %s -o - \
// RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=DIS
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// ldsid loads the space identifier of the space the base selects, or of a
// space register named in its two-bit field.  The encodings are GNU as's.

ldsid (%r5),%r4
// CHECK: ldsid (%r5), %r4 ; encoding: [0x00,0xa0,0x10,0xa4]
// DIS: 00 a0 10 a4 ldsid (%r5), %r4
ldsid (%sr1,%r19),%r20
// CHECK: ldsid (%sr1,%r19), %r20 ; encoding: [0x02,0x60,0x50,0xb4]
// DIS: 02 60 50 b4 ldsid (%sr1,%r19), %r20
ldsid (%sr3,%r1),%r1
// CHECK: ldsid (%sr3,%r1), %r1 ; encoding: [0x00,0x20,0xd0,0xa1]
// DIS: 00 20 d0 a1 ldsid (%sr3,%r1), %r1

.ifdef ERR
// ERR: error: this form takes only %sr0-%sr3
ldsid (%sr4,%r1),%r1
// ERR: error: expected: ldsid (sr,base), t
ldsid 4(%r1),%r1
// ERR: error: expected: ldsid (sr,base), t
ldsid %r2(%r1),%r1
.endif
