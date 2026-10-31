; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s

declare i32 @g(i32)

; The test on %p comes before the frame, with a return of its own.
define i32 @early(i32 %p) nounwind {
; CHECK-LABEL: early:
; CHECK-NOT: stw
; CHECK: comb,=
; CHECK: stw %r2, -20(%r30)
entry:
  %c = icmp eq i32 %p, 0
  br i1 %c, label %ret, label %body
body:
  %a = call i32 @g(i32 %p)
  %b = call i32 @g(i32 %a)
  %s = add i32 %a, %b
  br label %ret
ret:
  %r = phi i32 [ 0, %entry ], [ %s, %body ]
  ret i32 %r
}
