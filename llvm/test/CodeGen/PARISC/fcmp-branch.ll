; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8900 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8900 -O0 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=NOPT

; An FP branch tests the compare directly: no boolean in a general register.
; b is nullified when the compare is true, so it branches when it is false,
; and the inverse of an ordered condition must be the unordered one.

declare void @g()
declare void @h()

define void @olt_likely(double %x, double %y) nounwind {
; CHECK-LABEL: olt_likely:
; CHECK-NOT:   ldo 1(%r0)
; CHECK:       fcmp,dbl,< %fr5, %fr7
; CHECK-NEXT:  ftest
; CHECK-NEXT:  b .LBB0_
; CHECK-NEXT:  nop
  %c = fcmp olt double %x, %y
  br i1 %c, label %t, label %f, !prof !0
t:
  call void @g()
  ret void
f:
  call void @h()
  ret void
}

define void @olt_unlikely(double %x, double %y) nounwind {
; CHECK-LABEL: olt_unlikely:
; CHECK:       fcmp,dbl,!< %fr5, %fr7
; CHECK-NEXT:  ftest
; CHECK-NEXT:  b .LBB1_
; CHECK-NEXT:  nop
  %c = fcmp olt double %x, %y
  br i1 %c, label %t, label %f, !prof !1
t:
  call void @g()
  ret void
f:
  call void @h()
  ret void
}

define void @oeq(double %x, double %y) nounwind {
; CHECK-LABEL: oeq:
; CHECK:       fcmp,dbl,!= %fr5, %fr7
; CHECK-NEXT:  ftest
; CHECK-NEXT:  b .LBB2_
; CHECK-NEXT:  nop
  %c = fcmp oeq double %x, %y
  br i1 %c, label %t, label %f, !prof !1
t:
  call void @g()
  ret void
f:
  call void @h()
  ret void
}

define void @one(float %x, float %y) nounwind {
; CHECK-LABEL: one:
; CHECK:       fcmp,sgl,!<> %fr4L, %fr5L
; CHECK-NEXT:  ftest
; CHECK-NEXT:  b .LBB3_
; CHECK-NEXT:  nop
  %c = fcmp one float %x, %y
  br i1 %c, label %t, label %f, !prof !1
t:
  call void @g()
  ret void
f:
  call void @h()
  ret void
}

; Without block placement the taken edge is %f, reached when the compare fails.
define void @oge_noopt(double %x, double %y) nounwind {
; NOPT-LABEL: oge_noopt:
; NOPT:        fcmp,dbl,>= %fr{{[0-9]+}}, %fr{{[0-9]+}}
; NOPT-NEXT:   ftest
; NOPT-NEXT:   b .LBB
; NOPT-NEXT:   nop
  %c = fcmp oge double %x, %y
  br i1 %c, label %t, label %f
t:
  call void @g()
  ret void
f:
  call void @h()
  ret void
}

!0 = !{!"branch_weights", i32 1000, i32 1}
!1 = !{!"branch_weights", i32 1, i32 1000}
