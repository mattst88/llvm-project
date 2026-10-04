; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 < %s -o /dev/null

; A word's fixed-point multiply takes both words of one xmpyu product, the
; signed high word corrected by each operand the other's sign bit selects,
; and shifts them together.

; CHECK-LABEL: smulfix:
; CHECK:       xmpyu %fr5L, %fr4L, %fr4
; CHECK-NOT:   xmpyu
; CHECK-NOT:   __muldi3
; CHECK:       extrs %r25, 0, 1, [[SA:%r[0-9]+]]
; CHECK-NEXT:  and [[SA]], %r26,
; CHECK:       extrs %r26, 0, 1, [[SB:%r[0-9]+]]
; CHECK:       and [[SB]], %r25,
; CHECK:       shd {{%r[0-9]+}}, {{%r[0-9]+}}, 4, %r28
; CHECK:       .Lfunc_end0:
define i32 @smulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; CHECK-LABEL: umulfix:
; CHECK:       xmpyu %fr5L, %fr4L, %fr4
; CHECK-NEXT:  fstd %fr4, -64(%r30)
; CHECK-NEXT:  ldw -60(%r30), [[LO:%r[0-9]+]]
; CHECK-NEXT:  ldw -64(%r30), [[HI:%r[0-9]+]]
; CHECK-NEXT:  shd [[HI]], [[LO]], 4, %r28
; CHECK:       .Lfunc_end1:
define i32 @umulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; The high word decides the saturation.
; CHECK-LABEL: smulfixsat:
; CHECK:       xmpyu
; CHECK-NOT:   xmpyu
; CHECK:       ldo 7(%r0), [[MAX:%r[0-9]+]]
; CHECK-NEXT:  comb,<,n [[MAX]], [[HI:%r[0-9]+]],
; CHECK:       ldo -8(%r0), [[MIN:%r[0-9]+]]
; CHECK-NEXT:  comb,>=,n [[HI]], [[MIN]],
; CHECK:       .Lfunc_end2:
define i32 @smulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; CHECK-LABEL: umulfixsat:
; CHECK:       xmpyu
; CHECK:       ldw -64(%r30), [[HI:%r[0-9]+]]
; CHECK:       ldo 15(%r0), [[MAX:%r[0-9]+]]
; CHECK-NEXT:  comb,<<,n [[MAX]], [[HI]],
; CHECK:       .Lfunc_end3:
define i32 @umulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; A scale of the width is the high word.
; CHECK-LABEL: umulfix32:
; CHECK:       xmpyu %fr5L, %fr4L, %fr4
; CHECK-NEXT:  fstd %fr4, -64(%r30)
; CHECK-NEXT:  ldw -64(%r30), %r28
; CHECK:       .Lfunc_end4:
define i32 @umulfix32(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.i32(i32 %a, i32 %b, i32 32)
  ret i32 %r
}
