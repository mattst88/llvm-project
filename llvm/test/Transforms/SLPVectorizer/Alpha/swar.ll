; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -passes=slp-vectorizer -S < %s | FileCheck %s

; A longword is a vector of four bytes to the bitwise operations, and to
; nothing else: the XOR of two byte arrays becomes one of longwords, which
; AlphaLowerSWAR selects as such, and their sum stays a byte at a time.  No
; vector is wider than a longword: a quadword load of what four longword
; stores wrote takes a wrong-size replay trap on the EV6.

; CHECK-LABEL: @xor8(
; CHECK:      [[A:%.*]] = load <4 x i8>, ptr %q, align 4
; CHECK-NEXT: [[B:%.*]] = load <4 x i8>, ptr %p, align 4
; CHECK-NEXT: [[X:%.*]] = xor <4 x i8> [[B]], [[A]]
; CHECK-NEXT: [[C:%.*]] = load <4 x i8>, ptr %q4, align 4
; CHECK-NEXT: [[D:%.*]] = load <4 x i8>, ptr %p4, align 4
; CHECK-NEXT: [[Y:%.*]] = xor <4 x i8> [[D]], [[C]]
; CHECK-NEXT: store <4 x i8> [[X]], ptr %p, align 4
; CHECK-NEXT: store <4 x i8> [[Y]], ptr %p4, align 4
; CHECK-NOT:  <8 x i8>

; An unaligned load is five instructions, which is still cheaper than four
; byte loads and the byte operations besides.
; CHECK-LABEL: @xor_unaligned_src(
; CHECK:      load <4 x i8>, ptr %q, align 1
; CHECK:      xor <4 x i8>
; CHECK:      store <4 x i8> {{.*}}, ptr %p, align 4

; An unaligned store is ten, and a byte copy between unaligned buffers, as
; bzip2's move-to-front shift is, stays bytes.
; CHECK-LABEL: @xor_unaligned(
; CHECK-NOT:  <4 x i8>
; CHECK:      ret void
; CHECK-LABEL: @copy_unaligned(
; CHECK-NOT:  <4 x i8>
; CHECK:      ret void

; CHECK-LABEL: @add2(
; CHECK-NOT:  <2 x i16>
; CHECK:      ret void

define void @xor8(ptr %p, ptr %q) {
  %q1 = getelementptr i8, ptr %q, i64 1
  %p1 = getelementptr i8, ptr %p, i64 1
  %q2 = getelementptr i8, ptr %q, i64 2
  %p2 = getelementptr i8, ptr %p, i64 2
  %q3 = getelementptr i8, ptr %q, i64 3
  %p3 = getelementptr i8, ptr %p, i64 3
  %q4 = getelementptr i8, ptr %q, i64 4
  %p4 = getelementptr i8, ptr %p, i64 4
  %q5 = getelementptr i8, ptr %q, i64 5
  %p5 = getelementptr i8, ptr %p, i64 5
  %q6 = getelementptr i8, ptr %q, i64 6
  %p6 = getelementptr i8, ptr %p, i64 6
  %q7 = getelementptr i8, ptr %q, i64 7
  %p7 = getelementptr i8, ptr %p, i64 7
  %a0 = load i8, ptr %q, align 4
  %a1 = load i8, ptr %q1, align 1
  %a2 = load i8, ptr %q2, align 1
  %a3 = load i8, ptr %q3, align 1
  %a4 = load i8, ptr %q4, align 4
  %a5 = load i8, ptr %q5, align 1
  %a6 = load i8, ptr %q6, align 1
  %a7 = load i8, ptr %q7, align 1
  %b0 = load i8, ptr %p, align 4
  %b1 = load i8, ptr %p1, align 1
  %b2 = load i8, ptr %p2, align 1
  %b3 = load i8, ptr %p3, align 1
  %b4 = load i8, ptr %p4, align 4
  %b5 = load i8, ptr %p5, align 1
  %b6 = load i8, ptr %p6, align 1
  %b7 = load i8, ptr %p7, align 1
  %x0 = xor i8 %b0, %a0
  %x1 = xor i8 %b1, %a1
  %x2 = xor i8 %b2, %a2
  %x3 = xor i8 %b3, %a3
  %x4 = xor i8 %b4, %a4
  %x5 = xor i8 %b5, %a5
  %x6 = xor i8 %b6, %a6
  %x7 = xor i8 %b7, %a7
  store i8 %x0, ptr %p, align 4
  store i8 %x1, ptr %p1, align 1
  store i8 %x2, ptr %p2, align 1
  store i8 %x3, ptr %p3, align 1
  store i8 %x4, ptr %p4, align 4
  store i8 %x5, ptr %p5, align 1
  store i8 %x6, ptr %p6, align 1
  store i8 %x7, ptr %p7, align 1
  ret void
}
define void @xor_unaligned_src(ptr %p, ptr %q) {
  %q1 = getelementptr i8, ptr %q, i64 1
  %p1 = getelementptr i8, ptr %p, i64 1
  %q2 = getelementptr i8, ptr %q, i64 2
  %p2 = getelementptr i8, ptr %p, i64 2
  %q3 = getelementptr i8, ptr %q, i64 3
  %p3 = getelementptr i8, ptr %p, i64 3
  %a0 = load i8, ptr %q, align 1
  %a1 = load i8, ptr %q1, align 1
  %a2 = load i8, ptr %q2, align 1
  %a3 = load i8, ptr %q3, align 1
  %b0 = load i8, ptr %p, align 4
  %b1 = load i8, ptr %p1, align 1
  %b2 = load i8, ptr %p2, align 1
  %b3 = load i8, ptr %p3, align 1
  %x0 = xor i8 %b0, %a0
  %x1 = xor i8 %b1, %a1
  %x2 = xor i8 %b2, %a2
  %x3 = xor i8 %b3, %a3
  store i8 %x0, ptr %p, align 4
  store i8 %x1, ptr %p1, align 1
  store i8 %x2, ptr %p2, align 1
  store i8 %x3, ptr %p3, align 1
  ret void
}
define void @xor_unaligned(ptr %p, ptr %q) {
  %q1 = getelementptr i8, ptr %q, i64 1
  %p1 = getelementptr i8, ptr %p, i64 1
  %q2 = getelementptr i8, ptr %q, i64 2
  %p2 = getelementptr i8, ptr %p, i64 2
  %q3 = getelementptr i8, ptr %q, i64 3
  %p3 = getelementptr i8, ptr %p, i64 3
  %a0 = load i8, ptr %q, align 1
  %a1 = load i8, ptr %q1, align 1
  %a2 = load i8, ptr %q2, align 1
  %a3 = load i8, ptr %q3, align 1
  %b0 = load i8, ptr %p, align 1
  %b1 = load i8, ptr %p1, align 1
  %b2 = load i8, ptr %p2, align 1
  %b3 = load i8, ptr %p3, align 1
  %x0 = xor i8 %b0, %a0
  %x1 = xor i8 %b1, %a1
  %x2 = xor i8 %b2, %a2
  %x3 = xor i8 %b3, %a3
  store i8 %x0, ptr %p, align 1
  store i8 %x1, ptr %p1, align 1
  store i8 %x2, ptr %p2, align 1
  store i8 %x3, ptr %p3, align 1
  ret void
}
define void @copy_unaligned(ptr %p, ptr %q) {
  %q1 = getelementptr i8, ptr %q, i64 1
  %p1 = getelementptr i8, ptr %p, i64 1
  %q2 = getelementptr i8, ptr %q, i64 2
  %p2 = getelementptr i8, ptr %p, i64 2
  %q3 = getelementptr i8, ptr %q, i64 3
  %p3 = getelementptr i8, ptr %p, i64 3
  %a0 = load i8, ptr %q, align 1
  %a1 = load i8, ptr %q1, align 1
  %a2 = load i8, ptr %q2, align 1
  %a3 = load i8, ptr %q3, align 1
  store i8 %a0, ptr %p, align 1
  store i8 %a1, ptr %p1, align 1
  store i8 %a2, ptr %p2, align 1
  store i8 %a3, ptr %p3, align 1
  ret void
}
define void @add2(ptr %p, ptr %q) {
  %q1 = getelementptr i16, ptr %q, i64 1
  %p1 = getelementptr i16, ptr %p, i64 1
  %a0 = load i16, ptr %q, align 4
  %a1 = load i16, ptr %q1, align 1
  %b0 = load i16, ptr %p, align 4
  %b1 = load i16, ptr %p1, align 1
  %x0 = add i16 %b0, %a0
  %x1 = add i16 %b1, %a1
  store i16 %x0, ptr %p, align 4
  store i16 %x1, ptr %p1, align 1
  ret void
}
