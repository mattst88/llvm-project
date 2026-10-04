// RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s \
// RUN:   | llvm-readelf -s - | FileCheck %s

// .proc makes GNU as's current label a function, and .procend gives it the
// size up to there.  The current label is the last one defined, whatever
// instructions follow it (h), until .procend forgets it: if none is current
// at .proc, the one current at .procend is taken (m), and a label inside a
// procedure that has one is not (k).  The size .procend gives wins over a
// .size for the same function, before it or after (s1-s4; the kernel's
// ENDPROC writes one).  The types and sizes are what GNU as writes.

	.text
	.globl f
f:
	.proc
	.callinfo
	.entry
	nop
	bv %r0(%r2)
	nop
	.exit
	.procend
g:
	.proc
	.callinfo frame=64,calls,save_rp
	nop
	.procend
h:	nop
	.proc
	.callinfo
k:
	.procend
	.proc
	.callinfo
m:	nop
	nop
	.procend

// CHECK-DAG: 00000000    12 FUNC    GLOBAL DEFAULT     2 f
// CHECK-DAG: 0000000c     4 FUNC    LOCAL  DEFAULT     2 g
// CHECK-DAG: 00000010     4 FUNC    LOCAL  DEFAULT     2 h
// CHECK-DAG: 00000014     0 NOTYPE  LOCAL  DEFAULT     2 k
// CHECK-DAG: 00000014     8 FUNC    LOCAL  DEFAULT     2 m
// CHECK-DAG: 0000001c     4 FUNC    LOCAL  DEFAULT     2 s1
// CHECK-DAG: 00000024     4 FUNC    LOCAL  DEFAULT     2 s2
// CHECK-DAG: 0000002c     4 FUNC    LOCAL  DEFAULT     2 s3
// CHECK-DAG: 00000034     8 FUNC    LOCAL  DEFAULT     2 s4

s1:	.proc
	.callinfo
	.entry
	nop
	.exit
	nop
	.procend
	.size s1, .-s1
s2:	.proc
	.callinfo
	.entry
	nop
	.exit
	nop
	.procend
	.size s2, 100
s3:	.proc
	.callinfo
	.size s3, 64
	.entry
	nop
	.exit
	nop
	.procend
s4:	.proc
	.callinfo
	nop
	nop
	.procend
	.size s4, 4
