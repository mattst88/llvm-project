; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8900 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s

; A b takes an earlier instruction in its slot, or the first of its target.

define i32 @earlier(i32 %a, i32 %b, i32 %c, ptr %p) nounwind {
; CHECK-LABEL: earlier:
; CHECK:       b .LBB0_
; CHECK-NEXT:  stw %r28, 4(%r23)
entry:
  %t = icmp eq i32 %a, %b
  br i1 %t, label %x, label %y
x:
  %v = xor i32 %b, %c
  %p4 = getelementptr i32, ptr %p, i32 1
  store i32 %v, ptr %p4
  br label %out
y:
  %w = or i32 %b, %c
  store volatile i32 %w, ptr %p
  %q = add i32 %w, %c
  store volatile i32 %q, ptr %p
  br label %out
out:
  %r = phi i32 [ %v, %x ], [ %q, %y ]
  store volatile i32 %r, ptr %p
  store volatile i32 %r, ptr %p
  store volatile i32 %r, ptr %p
  store volatile i32 %r, ptr %p
  store volatile i32 %r, ptr %p
  store volatile i32 %r, ptr %p
  store volatile i32 %r, ptr %p
  ret i32 %r
}

; An FP branch's slot runs on both paths, so it can hold what ran before the
; compare, but not what the compare reads.
define double @fp(double %x, double %y, ptr %p, i32 %a) nounwind {
; CHECK-LABEL: fp:
; CHECK:       fadd,dbl %fr5, %fr7, [[S:%fr[0-9]+]]
; CHECK:       fcmp,dbl,{{.*}} [[S]]
; CHECK-NEXT:  ftest
; CHECK-NEXT:  b .LBB1_
; CHECK-NEXT:  stw
  %s = fadd double %x, %y
  store i32 %a, ptr %p
  %c = fcmp olt double %s, %y
  br i1 %c, label %t, label %f
t:
  store i32 0, ptr %p, align 4
  ret double %s
f:
  store i32 1, ptr %p, align 2
  ret double %x
}
