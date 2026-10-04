// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s \
// RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE

// GNU as's predefined names for the temporaries, the FP argument registers
// and cr24/cr25, in both modes; the words match its output.

// CHECK: copy %r22, %r5 ; encoding: [0x08,0x16,0x02,0x45]
// CHECK: copy %r21, %r5 ; encoding: [0x08,0x15,0x02,0x45]
// CHECK: copy %r20, %r5 ; encoding: [0x08,0x14,0x02,0x45]
// CHECK: copy %r19, %r5 ; encoding: [0x08,0x13,0x02,0x45]
// CHECK: add %r22, %r19, %r21 ; encoding: [0x0a,0x76,0x06,0x15]
copy %t1,%r5
copy %t2,%r5
copy %t3,%r5
copy %t4,%r5
add %t1,%t4,%t2

// CHECK: fcpy,dbl %fr4, %fr8 ; encoding: [0x30,0x80,0x48,0x08]
// CHECK: fcpy,dbl %fr5, %fr8 ; encoding: [0x30,0xa0,0x48,0x08]
// CHECK: fcpy,dbl %fr6, %fr8 ; encoding: [0x30,0xc0,0x48,0x08]
// CHECK: fcpy,dbl %fr7, %fr8 ; encoding: [0x30,0xe0,0x48,0x08]
// CHECK: fcpy,sgl %fr4L, %fr8L ; encoding: [0x30,0x80,0x40,0x08]
// CHECK: fldws 0(%r3), %fr5L ; encoding: [0x24,0x60,0x10,0x05]
// CHECK: fldds 8(%r3), %fr6 ; encoding: [0x2c,0x70,0x10,0x06]
// CHECK: xmpyu %fr4L, %fr7L, %fr8 ; encoding: [0x38,0x87,0x47,0x08]
fcpy,dbl %farg0,%fr8
fcpy,dbl %farg1,%fr8
fcpy,dbl %farg2,%fr8
fcpy,dbl %farg3,%fr8
fcpy,sgl %farg0,%fr8
fldw 0(%r3),%farg1
fldd 8(%r3),%farg2
xmpyu %farg0,%farg3,%fr8

// CHECK: mtctl %r1,%cr24 ; encoding: [0x03,0x01,0x18,0x40]
// CHECK: mfctl %cr25,%r3 ; encoding: [0x03,0x20,0x08,0xa3]
mtctl %r1,%ppda
mfctl %hta,%r3

// .reg takes them too.
// CHECK: copy %r20, %r6 ; encoding: [0x08,0x14,0x02,0x46]
tmp: .reg %t3
copy tmp,%r6

// The millicode return pointer is %r31, but %r2 in the 64-bit runtime.
// NARROW: copy %r31, %r5 ; encoding: [0x08,0x1f,0x02,0x45]
// NARROW: bv %r0(%r31) ; encoding: [0xeb,0xe0,0xc0,0x00]
// WIDE: copy %r2, %r5 ; encoding: [0x08,0x02,0x02,0x45]
// WIDE: bv %r0(%r2) ; encoding: [0xe8,0x40,0xc0,0x00]
copy %mrp,%r5
bv %r0(%mrp)
