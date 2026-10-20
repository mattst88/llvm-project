; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s

; A misaligned store clears the field in the quadwords it falls in and inserts
; the value.  For a zero the first of those is enough.

define void @quad(ptr %p) {
; CHECK-LABEL: quad:
; CHECK-NOT:     ins
; CHECK:         mskqh
; CHECK-NOT:     ins
; CHECK:         stq_u
; CHECK-NOT:     ins
; CHECK:         mskql
; CHECK-NOT:     ins
; CHECK:         stq_u
; CHECK:         ret
  store i64 0, ptr %p, align 1
  ret void
}

define void @word(ptr %p) {
; CHECK-LABEL: word:
; CHECK-NOT:     ins
; CHECK:         msklh
; CHECK-NOT:     ins
; CHECK:         stq_u
; CHECK-NOT:     ins
; CHECK:         mskll
; CHECK-NOT:     ins
; CHECK:         stq_u
; CHECK:         ret
  store i32 0, ptr %p, align 1
  ret void
}

; The quadword between the two ends is written whole.
define void @pair(ptr %p) {
; CHECK-LABEL: pair:
; CHECK-NOT:     ins
; CHECK:         mskqh
; CHECK-NEXT:    stq_u ${{[0-9]+}}, 15($16)
; CHECK-NEXT:    stq_u $31, 8($16)
; CHECK-NEXT:    mskql
; CHECK-NEXT:    stq_u ${{[0-9]+}}, 0($16)
; CHECK:         ret
  store i64 0, ptr %p, align 1
  %q = getelementptr i8, ptr %p, i64 8
  store i64 0, ptr %q, align 1
  ret void
}

; Half of the pair is zero.
define void @low_zero(ptr %p, i64 %x) {
; CHECK-LABEL: low_zero:
; CHECK:         mskqh [[HI:\$[0-9]+]], $16, [[HI]]
; CHECK-NEXT:    insqh $17, $16, [[T:\$[0-9]+]]
; CHECK-NEXT:    bis [[HI]], [[T]], [[HI]]
; CHECK-NEXT:    stq_u [[HI]], 15($16)
; CHECK-NEXT:    insql $17, $16, [[MID:\$[0-9]+]]
; CHECK-NEXT:    stq_u [[MID]], 8($16)
; CHECK-NEXT:    mskql [[LO:\$[0-9]+]], $16, [[LO]]
; CHECK-NEXT:    stq_u [[LO]], 0($16)
  store i64 0, ptr %p, align 1
  %q = getelementptr i8, ptr %p, i64 8
  store i64 %x, ptr %q, align 1
  ret void
}

define void @high_zero(ptr %p, i64 %x) {
; CHECK-LABEL: high_zero:
; CHECK:         mskqh [[HI:\$[0-9]+]], $16, [[HI]]
; CHECK-NEXT:    stq_u [[HI]], 15($16)
; CHECK-NEXT:    insqh $17, $16, [[MID:\$[0-9]+]]
; CHECK-NEXT:    stq_u [[MID]], 8($16)
; CHECK-NEXT:    mskql [[LO:\$[0-9]+]], $16, [[LO]]
; CHECK-NEXT:    insql $17, $16, [[T:\$[0-9]+]]
; CHECK-NEXT:    bis [[LO]], [[T]], [[LO]]
; CHECK-NEXT:    stq_u [[LO]], 0($16)
  store i64 %x, ptr %p, align 1
  %q = getelementptr i8, ptr %p, i64 8
  store i64 0, ptr %q, align 1
  ret void
}
