// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: llvm-mc -triple=hppa64-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym=ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR --implicit-check-not=error:

// The coprocessor loads and stores, cldw/cldd/cstw/cstd, with a unit, the
// completers and cache hints GNU as takes; the words match its output in
// both modes.  Units 0 and 1 are the FP coprocessor's and read back as
// fldw/fldd.

// CHECK: cldw,2	8(%r3), %r5                     ; encoding: [0x24,0x70,0x10,0x85]
cldw,2 8(%r3),%r5
// CHECK: cldw,7	-16(%r3), %r31                  ; encoding: [0x24,0x61,0x11,0xdf]
cldw,7 -16(%r3),%r31
// CHECK: cldw,3	15(%r3), %r5                    ; encoding: [0x24,0x7e,0x10,0xc5]
cldw,0x3 15(%r3),%r5
// CHECK: cldw,2	8(%sr1,%r3), %r5                ; encoding: [0x24,0x70,0x50,0x85]
cldw,2 8(%sr1,%r3),%r5
// CHECK: cldw,2,ma	8(%r3), %r5             ; encoding: [0x24,0x70,0x10,0xa5]
cldw,2,ma 8(%r3),%r5
// CHECK: cldw,2,mb	8(%r3), %r5             ; encoding: [0x24,0x70,0x30,0xa5]
cldw,2,mb 8(%r3),%r5
// CHECK: cldw,2,sl	8(%r3), %r5             ; encoding: [0x24,0x70,0x18,0x85]
cldw,2,sl 8(%r3),%r5
// CHECK: cldw,2,mb,sl	-1(%r3), %r5            ; encoding: [0x24,0x7f,0x38,0xa5]
cldw,2,mb,sl -1(%r3),%r5
// CHECK: cldw,2	%r4(%r3), %r5                   ; encoding: [0x24,0x64,0x00,0x85]
cldw,2 %r4(%r3),%r5
// CHECK: cldw,2,s	%r4(%r3), %r5                   ; encoding: [0x24,0x64,0x20,0x85]
cldw,2,s %r4(%r3),%r5
// CHECK: cldw,2,m	%r4(%r3), %r5                   ; encoding: [0x24,0x64,0x00,0xa5]
cldw,2,m %r4(%r3),%r5
// CHECK: cldw,2,sm,sl	%r4(%sr3,%r3), %r5      ; encoding: [0x24,0x64,0xe8,0xa5]
cldw,2,sm,sl %r4(%sr3,%r3),%r5
// CHECK: cldw,4	8(%r3), %r6                     ; encoding: [0x24,0x70,0x11,0x06]
cldws,4 8(%r3),%r6
// CHECK: cldw,4	%r4(%r3), %r6                   ; encoding: [0x24,0x64,0x01,0x06]
cldwx,4 %r4(%r3),%r6
// CHECK: cldw,4	%r8(%r3), %r6                   ; encoding: [0x24,0x68,0x01,0x06]
cldwx,4 8(%r3),%r6
// CHECK: cldd,1	8(%r3), %r5                     ; encoding: [0x2c,0x70,0x10,0x45]
cldd,1 8(%r3),%r5
// CHECK: cldd,2,ma	-8(%sr2,%r3), %r5       ; encoding: [0x2c,0x71,0x90,0xa5]
cldd,2,ma -8(%sr2,%r3),%r5
// CHECK: cldd,7,s	%r4(%r3), %r5                   ; encoding: [0x2c,0x64,0x21,0xc5]
cldd,7,s %r4(%r3),%r5
// CHECK: cstw,2	%r5, 8(%r3)                     ; encoding: [0x24,0x70,0x12,0x85]
cstw,2 %r5,8(%r3)
// CHECK: cstw,2,ma,bc	%r5, 8(%r3)             ; encoding: [0x24,0x70,0x16,0xa5]
cstw,2,ma,bc %r5,8(%r3)
// CHECK: cstw,2,sl	%r5, %r4(%r3)           ; encoding: [0x24,0x64,0x0a,0x85]
cstw,2,sl %r5,%r4(%r3)
// CHECK: cstw,6,s,bc	%r5, %r4(%sr1,%r3)      ; encoding: [0x24,0x64,0x67,0x85]
cstw,6,s,bc %r5,%r4(%sr1,%r3)
// CHECK: cstw,5	%r7, -4(%r3)                    ; encoding: [0x24,0x79,0x13,0x47]
cstws,5 %r7,-4(%r3)
// CHECK: cstw,5,m	%r7, %r4(%r3)                   ; encoding: [0x24,0x64,0x03,0x67]
cstwx,5,m %r7,%r4(%r3)
// CHECK: cstd,1,mb	%r5, 15(%r3)            ; encoding: [0x2c,0x7e,0x32,0x65]
cstd,1,mb %r5,15(%r3)
// CHECK: cstd,3	%r5, 8(%sr2,%r3)                ; encoding: [0x2c,0x70,0x92,0xc5]
cstd,3 %r5,8(%sr2,%r3)
// CHECK: cstd,3,sm,sl	%r5, %r4(%r3)           ; encoding: [0x2c,0x64,0x2a,0xe5]
cstd,3,sm,sl %r5,%r4(%r3)
// CHECK: cldw,0	8(%r3), %r5                     ; encoding: [0x24,0x70,0x10,0x05]
cldw,0 8(%r3),%r5
// CHECK: cldw,1	8(%r3), %r5                     ; encoding: [0x24,0x70,0x10,0x45]
cldw,1 8(%r3),%r5
// CHECK: cldd,0	8(%r3), %r5                     ; encoding: [0x2c,0x70,0x10,0x05]
cldd,0 8(%r3),%r5

.ifdef ERR
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: cldw,uid[,cmplt][,sl] addr, r
cldw 8(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: unit must be in the range [0, 7]
cldw,8 8(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: displacement must be in the range [-16, 15]
cldw,2 16(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: displacement must be in the range [-16, 15]
cldw,2 -17(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: displacement must be in the range [-16, 15]
cldw,2 foo(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: cldw,uid[,cmplt][,sl] addr, r
cldw,2,o 8(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: cldw,uid[,cmplt][,sl] addr, r
cldw,2,bc 8(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: cldw,uid[,cmplt][,sl] addr, r
cldw,2,sl,sm %r4(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: register-indexed address x(base)
cldw,2,s 8(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: cldw,uid[,cmplt][,sl] addr, r
cldw,2,ma %r4(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: cldw,uid[,cmplt][,sl] addr, r
cldws,2 %r4(%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: space register must be %sr0, %sr1, %sr2 or %sr3
cldw,2 8(%sr4,%r3),%r5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected: cstw,uid[,cmplt][,bc|,sl] r, addr
cstw,2,mb %r5,%r4(%r3)
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected a general register
cldw,2 8(%r3),%fr5
// ERR: :[[@LINE+1]]:{{[0-9]+}}: error: expected a general register
cstd,2 %fr5,8(%r3)
.endif
