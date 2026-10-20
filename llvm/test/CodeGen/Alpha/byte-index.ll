; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; A table indexed by one byte of a word, as AES's round tables are, is an
; extbl and a scaled add.  DAGCombine folds the scale into the shift and mask
; first, so without matching the folded forms the index is a shift, a mask
; (often needing its own lda) and an unscaled add.

; (x >> 6) & 0x3fc
; CHECK-LABEL: b1:
; CHECK:       extbl $16, 1, $0
; CHECK-NEXT:  ldq $1, T($29)
; CHECK-NEXT:  s4addq $0, $1, $0
; CHECK-NEXT:  ldl $0, 0($0)
@T = external global [1024 x i32]
@U = external global [256 x i64]
define i32 @b1(i32 %x) {
  %s = lshr i32 %x, 8
  %m = and i32 %s, 255
  %i = zext i32 %m to i64
  %p = getelementptr [1024 x i32], ptr @T, i64 0, i64 %i
  %v = load i32, ptr %p
  ret i32 %v
}

; (x & 0xff000000) >> 22
; CHECK-LABEL: b3:
; CHECK:       extbl $16, 3, $0
; CHECK-NEXT:  ldq $1, T($29)
; CHECK-NEXT:  s4addq $0, $1, $0
define i32 @b3(i32 %x) {
  %s = lshr i32 %x, 24
  %i = zext i32 %s to i64
  %p = getelementptr [1024 x i32], ptr @T, i64 0, i64 %i
  %v = load i32, ptr %p
  ret i32 %v
}

; A constant offset into the table still folds into the load.
; CHECK-LABEL: b2off:
; CHECK:       extbl $16, 2, $0
; CHECK:       s4addq $0, $1, $0
; CHECK-NEXT:  ldl $0, 1024($0)
define i32 @b2off(i32 %x) {
  %s = lshr i32 %x, 16
  %m = and i32 %s, 255
  %i = zext i32 %m to i64
  %j = add i64 %i, 256
  %p = getelementptr [1024 x i32], ptr @T, i64 0, i64 %j
  %v = load i32, ptr %p
  ret i32 %v
}

; Eight-byte elements take s8addq.
; CHECK-LABEL: q5:
; CHECK:       extbl $16, 5, $0
; CHECK:       s8addq $0, $1, $0
define i64 @q5(i64 %x) {
  %s = lshr i64 %x, 40
  %m = and i64 %s, 255
  %p = getelementptr [256 x i64], ptr @U, i64 0, i64 %m
  %v = load i64, ptr %p
  ret i64 %v
}

; The shift and mask have a user other than an add here, so they stay.
; CHECK-LABEL: shared:
; CHECK-NOT:   extbl
; CHECK:       ret
define i64 @shared(i64 %x, ptr %out) {
  %s = lshr i64 %x, 6
  %m = and i64 %s, 1020
  store i64 %m, ptr %out
  %p = getelementptr i8, ptr @T, i64 %m
  %v = load i32, ptr %p
  %r = zext i32 %v to i64
  ret i64 %r
}

; One byte indexing two tables shares the extbl.
; CHECK-LABEL: two_tables:
; CHECK:       extbl $16, 1, [[B:\$[0-9]+]]
; CHECK-NOT:   extbl
; CHECK:       s4addq [[B]],
; CHECK:       s4addq [[B]],
; CHECK-NOT:   extbl
; CHECK:       ret
define i32 @two_tables(i64 %x, ptr %t2) {
  %s = lshr i64 %x, 6
  %m = and i64 %s, 1020
  %p = getelementptr i8, ptr @T, i64 %m
  %v = load i32, ptr %p
  %q = getelementptr i8, ptr %t2, i64 %m
  %w = load i32, ptr %q
  %r = xor i32 %v, %w
  ret i32 %r
}
