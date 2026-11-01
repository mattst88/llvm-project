; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs \
; RUN:   -parisc-divide-order=false < %s | FileCheck %s --check-prefix=OFF

; Work that doesn't need the quotient goes before the divide, so that fewer
; instructions separate it from the next iteration's.
define void @hoist(ptr %p, ptr %r, double %x, double %y, i32 %n) {
; CHECK-LABEL: hoist:
; CHECK:       fmpy,dbl
; CHECK-NEXT:  nop
; CHECK-NEXT:  fdiv,dbl
; CHECK-NEXT:  fadd,dbl
; OFF-LABEL:   hoist:
; OFF:         fdiv,dbl
; OFF-NEXT:    fldd
; OFF-NEXT:    fmpy,dbl
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %q = getelementptr double, ptr %p, i32 %i
  %v = load double, ptr %q
  %a = fdiv double %x, %v
  %t = getelementptr double, ptr %r, i32 %i
  %w = load double, ptr %t
  %m = fmul double %w, %y
  %s = fadd double %a, %m
  store double %s, ptr %q
  %i.next = add i32 %i, 1
  %c = icmp ne i32 %i.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; Three divides stay where they were, each apart from its use.
define double @three(double %x, double %y, double %z, ptr %p) {
; CHECK-LABEL: three:
; CHECK:       fdiv,dbl
; CHECK:       fdiv,dbl
; CHECK:       fdiv,dbl
; CHECK:       fldd
  %a = fdiv double %x, %y
  %b = fdiv double %y, %z
  %c = fdiv double %z, %x
  %v = load double, ptr %p
  %m = fmul double %v, %y
  %s = fadd double %a, %b
  %t = fadd double %s, %c
  %u = fadd double %t, %m
  ret double %u
}
