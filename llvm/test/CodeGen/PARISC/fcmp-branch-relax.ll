; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; An FP branch past b's reach is reversed over a long branch, on the inverse
; compare.

define void @f(double %x, double %y) {
; CHECK-LABEL: f:
; CHECK:       fcmp,dbl,!= %fr5, %fr7
; CHECK-NEXT:  ftest
; CHECK-NEXT:  b .LBB0_
; CHECK-NEXT:  nop
; CHECK:       bl {{\.Ltmp[0-9]+}}, %r1
entry:
  br label %top
top:
  call void asm sideeffect ".space 300000", ""()
  %c = fcmp oeq double %x, %y
  br i1 %c, label %done, label %top, !prof !0
done:
  ret void
}

!0 = !{!"branch_weights", i32 1, i32 1000}
