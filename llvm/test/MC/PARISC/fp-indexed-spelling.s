// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu -show-encoding %s | FileCheck %s

// PA 2.0 spells the FP indexed loads and stores without the x, as it does
// the integer ones: fldw x(b) is fldwx, and fldw,s takes the completers of
// fldwx,s.  A number where the index goes is still a displacement.  The
// encodings are GNU as's, in both modes.

fldw %r4(%r11),%fr5
// CHECK: fldwx %r4(%r11), %fr5L ; encoding: [0x25,0x64,0x00,0x05]
fldw,s %r4(%r11),%fr5R
// CHECK: fldwx,s %r4(%r11), %fr5R ; encoding: [0x25,0x64,0x20,0x45]
fldw,m %r4(%sr1,%r11),%fr5
// CHECK: fldwx,m %r4(%sr1,%r11), %fr5L ; encoding: [0x25,0x64,0x40,0x25]
fldw,s,m %r4(%r11),%fr5
// CHECK: fldwx,sm %r4(%r11), %fr5L ; encoding: [0x25,0x64,0x20,0x25]
fldd %r4(%r11),%fr5
// CHECK: flddx %r4(%r11), %fr5 ; encoding: [0x2d,0x64,0x00,0x05]
fldd,sm %r4(%r11),%fr5
// CHECK: flddx,sm %r4(%r11), %fr5 ; encoding: [0x2d,0x64,0x20,0x25]
fstw %fr5,%r4(%r11)
// CHECK: fstwx %fr5L, %r4(%r11) ; encoding: [0x25,0x64,0x02,0x05]
fstw,sm %fr5R,%r4(%r11)
// CHECK: fstwx,sm %fr5R, %r4(%r11) ; encoding: [0x25,0x64,0x22,0x65]
fstd %fr5,%r4(%r11)
// CHECK: fstdx %fr5, %r4(%r11) ; encoding: [0x2d,0x64,0x02,0x05]
fstd,m %fr5,%r4(%sr2,%r11)
// CHECK: fstdx,m %fr5, %r4(%sr2,%r11) ; encoding: [0x2d,0x64,0x82,0x25]
fldw 4(%r11),%fr5
// CHECK: fldws 4(%r11), %fr5L ; encoding: [0x25,0x68,0x10,0x05]
fstd %fr5,8(%r11)
// CHECK: fstds %fr5, 8(%r11) ; encoding: [0x2d,0x70,0x12,0x05]
