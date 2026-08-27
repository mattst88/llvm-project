; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A double's bits truncated and stored folds into a store narrower than its
; value, of a value that came straight out of a floating register.  That made
; the value floating too, and nothing selects a byte store of a floating
; register: the function fell back.  A store or load narrower than its value
; is an integer one, so the value is moved to an integer register first.

define void @byte(double %d, ptr %p) {
; CHECK-LABEL: byte:
; CHECK:      stt $f16, 8($30)
; CHECK-NEXT: ldq [[V:\$[0-9]+]], 8($30)
; CHECK:      insbl [[V]], $17,
; CHECK:      stq_u
  %b = bitcast double %d to i64
  %t = trunc i64 %b to i8
  store i8 %t, ptr %p
  ret void
}

define void @word(double %x, double %y, i1 %c, ptr %p) {
; CHECK-LABEL: word:
; CHECK:      stt $f{{[0-9]+}}, [[OFF:[0-9]+]]($30){{$}}
; CHECK-NEXT: ldq [[V:\$[0-9]+]], [[OFF]]($30)
; CHECK:      inswl [[V]],
; CHECK:      stq_u
  br i1 %c, label %t, label %f
t:
  br label %j
f:
  br label %j
j:
  %v = phi double [ %x, %t ], [ %y, %f ]
  %b = bitcast double %v to i64
  %s = trunc i64 %b to i16
  store i16 %s, ptr %p
  ret void
}
