; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,BWX
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev5 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NOBWX

; Bytes assembled into a longword or quadword become one misaligned load: two
; ldq_u, an extract from each and an or.

; CHECK-LABEL: c2l:
; CHECK-NOT: ldbu
; CHECK-DAG: ldq_u [[HI:\$[0-9]+]], 3($16)
; CHECK-DAG: ldq_u [[LO:\$[0-9]+]], 0($16)
; CHECK-DAG: extlh [[HI]], $16,
; CHECK-DAG: extll [[LO]], $16,
; CHECK-NOT: ldbu
; CHECK: ret
define i64 @c2l(ptr %c) {
  %b0 = load i8, ptr %c, align 1
  %p1 = getelementptr inbounds i8, ptr %c, i64 1
  %b1 = load i8, ptr %p1, align 1
  %p2 = getelementptr inbounds i8, ptr %c, i64 2
  %b2 = load i8, ptr %p2, align 1
  %p3 = getelementptr inbounds i8, ptr %c, i64 3
  %b3 = load i8, ptr %p3, align 1
  %z0 = zext i8 %b0 to i64
  %z1 = zext i8 %b1 to i64
  %z2 = zext i8 %b2 to i64
  %z3 = zext i8 %b3 to i64
  %s1 = shl nuw nsw i64 %z1, 8
  %s2 = shl nuw nsw i64 %z2, 16
  %s3 = shl nuw nsw i64 %z3, 24
  %o1 = or disjoint i64 %s1, %z0
  %o2 = or disjoint i64 %o1, %s2
  %o3 = or disjoint i64 %o2, %s3
  ret i64 %o3
}

; CHECK-LABEL: c2q:
; CHECK-NOT: ldbu
; CHECK-DAG: ldq_u [[HI:\$[0-9]+]], 7($16)
; CHECK-DAG: ldq_u [[LO:\$[0-9]+]], 0($16)
; CHECK-DAG: extqh [[HI]], $16,
; CHECK-DAG: extql [[LO]], $16,
; CHECK-NOT: ldbu
; CHECK: ret
define i64 @c2q(ptr %c) {
  %b0 = load i8, ptr %c, align 1
  %p1 = getelementptr inbounds i8, ptr %c, i64 1
  %b1 = load i8, ptr %p1, align 1
  %p2 = getelementptr inbounds i8, ptr %c, i64 2
  %b2 = load i8, ptr %p2, align 1
  %p3 = getelementptr inbounds i8, ptr %c, i64 3
  %b3 = load i8, ptr %p3, align 1
  %z0 = zext i8 %b0 to i64
  %z1 = zext i8 %b1 to i64
  %z2 = zext i8 %b2 to i64
  %z3 = zext i8 %b3 to i64
  %s1 = shl nuw nsw i64 %z1, 8
  %s2 = shl nuw nsw i64 %z2, 16
  %s3 = shl nuw nsw i64 %z3, 24
  %o1 = or disjoint i64 %s1, %z0
  %o2 = or disjoint i64 %o1, %s2
  %lo = or disjoint i64 %o2, %s3
  %p4 = getelementptr inbounds i8, ptr %c, i64 4
  %b4 = load i8, ptr %p4, align 1
  %p5 = getelementptr inbounds i8, ptr %c, i64 5
  %b5 = load i8, ptr %p5, align 1
  %p6 = getelementptr inbounds i8, ptr %c, i64 6
  %b6 = load i8, ptr %p6, align 1
  %p7 = getelementptr inbounds i8, ptr %c, i64 7
  %b7 = load i8, ptr %p7, align 1
  %z4 = zext i8 %b4 to i64
  %z5 = zext i8 %b5 to i64
  %z6 = zext i8 %b6 to i64
  %z7 = zext i8 %b7 to i64
  %s4 = shl nuw nsw i64 %z4, 32
  %s5 = shl nuw nsw i64 %z5, 40
  %s6 = shl nuw nsw i64 %z6, 48
  %s7 = shl nuw i64 %z7, 56
  %o4 = or disjoint i64 %lo, %s4
  %o5 = or disjoint i64 %o4, %s5
  %o6 = or disjoint i64 %o5, %s6
  %o7 = or disjoint i64 %o6, %s7
  ret i64 %o7
}

; With BWX a word stays two byte loads: ldq_u and extracts are no cheaper.
; Without it each byte is an ldq_u and an extbl, and the word is one load.
; CHECK-LABEL: c2w:
; BWX-DAG: ldbu {{\$[0-9]+}}, 1($16)
; BWX-DAG: ldbu {{\$[0-9]+}}, 0($16)
; BWX-NOT: ldq_u
; NOBWX-NOT: extbl
; NOBWX-DAG: ldq_u [[HI:\$[0-9]+]], 1($16)
; NOBWX-DAG: ldq_u [[LO:\$[0-9]+]], 0($16)
; NOBWX-DAG: extwh [[HI]], $16,
; NOBWX-DAG: extwl [[LO]], $16,
; NOBWX-NOT: extbl
; CHECK: ret
define i64 @c2w(ptr %c) {
  %b0 = load i8, ptr %c, align 1
  %p1 = getelementptr inbounds i8, ptr %c, i64 1
  %b1 = load i8, ptr %p1, align 1
  %z0 = zext i8 %b0 to i64
  %z1 = zext i8 %b1 to i64
  %s1 = shl nuw nsw i64 %z1, 8
  %o1 = or disjoint i64 %s1, %z0
  ret i64 %o1
}

; Byte stores of a longword stay byte stores: a misaligned store reads,
; merges and writes back two quadwords.
; CHECK-LABEL: l2c:
; BWX-NOT: stq_u
; BWX-COUNT-4: stb
; BWX-NOT: stq_u
; CHECK: ret
define void @l2c(i64 %l, ptr %c) {
  %b0 = trunc i64 %l to i8
  store i8 %b0, ptr %c, align 1
  %s1 = lshr i64 %l, 8
  %b1 = trunc i64 %s1 to i8
  %p1 = getelementptr inbounds i8, ptr %c, i64 1
  store i8 %b1, ptr %p1, align 1
  %s2 = lshr i64 %l, 16
  %b2 = trunc i64 %s2 to i8
  %p2 = getelementptr inbounds i8, ptr %c, i64 2
  store i8 %b2, ptr %p2, align 1
  %s3 = lshr i64 %l, 24
  %b3 = trunc i64 %s3 to i8
  %p3 = getelementptr inbounds i8, ptr %c, i64 3
  store i8 %b3, ptr %p3, align 1
  ret void
}

; Big-endian bytes stay byte loads: the misaligned load would need a byte swap,
; which Alpha has no instruction for, as well -- sqlite's get4byte.
; CHECK-LABEL: be32:
; CHECK-NOT: extlh
; BWX-COUNT-4: ldbu
; CHECK-NOT: extlh
; CHECK: ret
define i64 @be32(ptr %c) {
  %b0 = load i8, ptr %c, align 1
  %p1 = getelementptr inbounds i8, ptr %c, i64 1
  %b1 = load i8, ptr %p1, align 1
  %p2 = getelementptr inbounds i8, ptr %c, i64 2
  %b2 = load i8, ptr %p2, align 1
  %p3 = getelementptr inbounds i8, ptr %c, i64 3
  %b3 = load i8, ptr %p3, align 1
  %z0 = zext i8 %b0 to i32
  %z1 = zext i8 %b1 to i32
  %z2 = zext i8 %b2 to i32
  %z3 = zext i8 %b3 to i32
  %s0 = shl nuw i32 %z0, 24
  %s1 = shl nuw nsw i32 %z1, 16
  %s2 = shl nuw nsw i32 %z2, 8
  %o1 = or disjoint i32 %s0, %s1
  %o2 = or disjoint i32 %o1, %s2
  %o3 = or disjoint i32 %o2, %z3
  %r = zext i32 %o3 to i64
  ret i64 %r
}

; A 4-aligned copy of two longwords stays two ldl and two stl: merging them
; into a quadword would make the load a misaligned ldq_u pair.

; CHECK-LABEL: copy2l:
; CHECK-NOT: ldq_u
; CHECK-DAG: ldl {{\$[0-9]+}}, 0($17)
; CHECK-DAG: ldl {{\$[0-9]+}}, 4($17)
; CHECK-DAG: stl {{\$[0-9]+}}, 0($16)
; CHECK-DAG: stl {{\$[0-9]+}}, 4($16)
; CHECK-NOT: ldq_u
; CHECK: ret
define void @copy2l(ptr align 8 %d, ptr align 4 %s) {
  %a = load i32, ptr %s, align 4
  %ps = getelementptr inbounds i8, ptr %s, i64 4
  %b = load i32, ptr %ps, align 4
  store i32 %a, ptr %d, align 8
  %pd = getelementptr inbounds i8, ptr %d, i64 4
  store i32 %b, ptr %pd, align 4
  ret void
}
