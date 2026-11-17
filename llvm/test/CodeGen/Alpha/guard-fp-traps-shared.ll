; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s

; A divide that traps on a zero divisor goes behind a branch on the condition
; that rules one out even when it has several uses, so long as all of them are
; on the same side of selects on that condition.

; p = m == 0 ? 0 : x / m;  q = m == 0 ? 1 : x / m;
; CHECK-LABEL: two_selects:
; CHECK-NOT:   divt
; CHECK:       fb{{eq|ne}}
; CHECK:       divt
; CHECK-NOT:   divt
; CHECK:       .end two_selects
define double @two_selects(double %x, double %m) {
  %z = fcmp oeq double %m, 0.0
  %q = fdiv double %x, %m
  %a = select i1 %z, double 0.0, double %q
  %b = select i1 %z, double 1.0, double %q
  %r = fmul double %a, %b
  ret double %r
}

; The selects need not be next to each other.
; CHECK-LABEL: apart:
; CHECK-NOT:   divt
; CHECK:       fb{{eq|ne}}
; CHECK:       divt
; CHECK:       .end apart
define double @apart(double %x, double %m) {
  %z = fcmp oeq double %m, 0.0
  %q = fdiv double %x, %m
  %a = select i1 %z, double 0.0, double %q
  %s = fadd double %a, %x
  %b = select i1 %z, double 1.0, double %q
  %r = fmul double %s, %b
  ret double %r
}

; CHECK-LABEL: squared:
; CHECK-NOT:   divt
; CHECK:       fb{{eq|ne}}
; CHECK:       divt
; CHECK:       .end squared
define double @squared(double %x, double %m) {
  %z = fcmp oeq double %m, 0.0
  %q = fdiv double %x, %m
  %s = fmul double %q, %q
  %a = select i1 %z, double 0.0, double %s
  ret double %a
}

; However much is computed from it.
; CHECK-LABEL: long:
; CHECK-NOT:   divt
; CHECK:       fb{{eq|ne}}
; CHECK:       divt
; CHECK:       .end long
define double @long(double %x, double %m) {
  %z = fcmp oeq double %m, 0.0
  %t0 = fdiv double %x, %m
  %t1 = fadd double %t0, %x
  %t2 = fadd double %t1, %x
  %t3 = fadd double %t2, %x
  %t4 = fadd double %t3, %x
  %t5 = fadd double %t4, %x
  %t6 = fadd double %t5, %x
  %t7 = fadd double %t6, %x
  %t8 = fadd double %t7, %x
  %t9 = fadd double %t8, %x
  %t10 = fadd double %t9, %x
  %t11 = fadd double %t10, %x
  %t12 = fadd double %t11, %x
  %t13 = fadd double %t12, %x
  %t14 = fadd double %t13, %x
  %t15 = fadd double %t14, %x
  %t16 = fadd double %t15, %x
  %t17 = fadd double %t16, %x
  %t18 = fadd double %t17, %x
  %t19 = fadd double %t18, %x
  %t20 = fadd double %t19, %x
  %a = select i1 %z, double 0.0, double %t20
  ret double %a
}

; Both conditions guard the divide of a nested select.
; CHECK-LABEL: nested:
; CHECK-NOT:   divt
; CHECK:       {{^[[:space:]]+[bf]+(eq|ne|lbc|lbs)}}
; CHECK-NOT:   divt
; CHECK:       {{^[[:space:]]+[bf]+(eq|ne|lbc|lbs)}}
; CHECK:       divt
; CHECK:       .end nested
define double @nested(i1 %c, i1 %d, double %x, double %m) {
  %q = fdiv double %x, %m
  %a = select i1 %d, double %q, double 0.0
  %b = select i1 %c, double %a, double 1.0
  ret double %b
}

; Used on different sides, it runs whatever the condition is.
; CHECK-LABEL: both_sides:
; CHECK:       divt
; CHECK:       fcmov
; CHECK:       .end both_sides
define double @both_sides(i1 %c, double %x, double %m) {
  %q = fdiv double %x, %m
  %a = select i1 %c, double 0.0, double %q
  %b = select i1 %c, double %q, double 1.0
  %r = fmul double %a, %b
  ret double %r
}
