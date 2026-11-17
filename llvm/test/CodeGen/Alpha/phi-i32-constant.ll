; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; A negative i32 constant flowing into a phi is built sign-extended by a
; single lda, not zero-extended with a zapnot.

; CHECK-LABEL: wrap:
; CHECK-NOT: zapnot
; CHECK: lda ${{[0-9]+}}, -31($31)
; CHECK-NOT: zapnot
; CHECK: ret
define i32 @wrap(i32 %x, i1 %c, ptr %p) {
entry:
  br i1 %c, label %then, label %join

then:
  store i32 0, ptr %p
  br label %join

join:
  %d = phi i32 [ 313, %then ], [ -31, %entry ]
  %r = add nsw i32 %d, %x
  %i = sext i32 %r to i64
  %a = getelementptr inbounds i32, ptr %p, i64 %i
  %v = load i32, ptr %a
  ret i32 %v
}
