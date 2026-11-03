; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -enable-aa-sched-mi=false < %s \
; RUN:   | FileCheck %s --check-prefix=NOAA

; The store and the load are of different types, so alias analysis lets the
; scheduler start the load before the store's operand is ready.  Without it the
; load waits behind the store.

; CHECK-LABEL: f:
; CHECK:      ldt $f0, 8($17)
; CHECK-NEXT: mulq $18, $19, $0
; CHECK:      stq $0, 0($16)
; NOAA-LABEL: f:
; NOAA:      stq $0, 0($16)
; NOAA-NEXT: ldt $f0, 8($17)
define double @f(ptr %a, ptr %b, i64 %x, i64 %y, double %z) {
  %m = mul i64 %x, %y
  store i64 %m, ptr %a, !tbaa !1
  %p = getelementptr double, ptr %b, i64 1
  %v = load double, ptr %p, !tbaa !4
  %r = fmul double %v, %z
  ret double %r
}

!0 = !{!"tbaa root"}
!1 = !{!2, !2, i64 0}
!2 = !{!"long", !3, i64 0}
!3 = !{!"omnipotent char", !0, i64 0}
!4 = !{!5, !5, i64 0}
!5 = !{!"double", !3, i64 0}
