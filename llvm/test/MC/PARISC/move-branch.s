// RUN: llvm-mc -triple=hppa-unknown-linux-gnu --show-encoding %s | FileCheck %s
// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu --defsym ERR=1 %s -o /dev/null 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ERR

// movb and movib take the shift/extract/deposit conditions: none (never), =,
// <, od, tr, <>, >=, and ev, then an optional ,n.  All expected bytes match
// GNU as byte-for-byte.

// CHECK: movb %r3, %r26, 8 ; encoding: [0xcb,0x43,0x00,0x10]
	movb %r3,%r26,8
// CHECK: movb,n %r3, %r26, 8 ; encoding: [0xcb,0x43,0x00,0x12]
	movb,n %r3,%r26,8
// CHECK: movb,= %r3, %r26, 8 ; encoding: [0xcb,0x43,0x20,0x10]
	movb,= %r3,%r26,8
// CHECK: movb,< %r3, %r26, 8 ; encoding: [0xcb,0x43,0x40,0x10]
	movb,< %r3,%r26,8
// CHECK: movb,od %r3, %r26, 8 ; encoding: [0xcb,0x43,0x60,0x10]
	movb,od %r3,%r26,8
// CHECK: movb,tr %r3, %r26, 8 ; encoding: [0xcb,0x43,0x80,0x10]
	movb,tr %r3,%r26,8
// CHECK: movb,<> %r3, %r26, 8 ; encoding: [0xcb,0x43,0xa0,0x10]
	movb,<> %r3,%r26,8
// CHECK: movb,>= %r3, %r26, 8 ; encoding: [0xcb,0x43,0xc0,0x10]
	movb,>= %r3,%r26,8
// CHECK: movb,ev,n %r3, %r26, 8 ; encoding: [0xcb,0x43,0xe0,0x12]
	movb,ev,n %r3,%r26,8
// CHECK: movib 5, %r26, 8 ; encoding: [0xcf,0x4a,0x00,0x10]
	movib 5,%r26,8
// CHECK: movib,n -1, %r26, 8 ; encoding: [0xcf,0x5f,0x00,0x12]
	movib,n -1,%r26,8
// CHECK: movib,od 5, %r26, 8 ; encoding: [0xcf,0x4a,0x60,0x10]
	movib,od 5,%r26,8
// CHECK: movib,ev,n 5, %r26, 8 ; encoding: [0xcf,0x4a,0xe0,0x12]
	movib,ev,n 5,%r26,8

// GNU as has no <=, >, or never here.
.ifdef ERR
// ERR: [[@LINE+1]]:6: error: unknown token in expression
	movb,<= %r3,%r26,8
// ERR: [[@LINE+1]]:6: error: unknown token in expression
	movb,> %r3,%r26,8
// ERR: [[@LINE+1]]:6: error: unknown token in expression
	movb,never %r3,%r26,8
.endif
