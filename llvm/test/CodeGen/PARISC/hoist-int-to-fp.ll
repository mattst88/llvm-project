; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -stop-after=parisc-hoist-int-to-fp < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -stop-after=parisc-hoist-int-to-fp \
; RUN:   -parisc-int-to-fp-before-branch=0 < %s | FileCheck %s --check-prefix=OFF

; Both successors convert %k, at different depths: convert it once before the
; branch.
; CHECK-LABEL: define double @both(
; CHECK:       entry:
; CHECK:         %conv = sitofp i32 %k to double
; CHECK-NEXT:    br i1
; CHECK:       then:
; CHECK-NOT:     sitofp
; CHECK:         fmul double %d, %conv
; CHECK:       else:
; CHECK-NOT:     sitofp
; CHECK:         fmul double %d, %conv
; OFF-LABEL:   define double @both(
; OFF:         then:
; OFF:           sitofp
; OFF:         else:
; OFF:           sitofp
define double @both(i32 %k, i1 %c, ptr %p, double %d) {
entry:
  br i1 %c, label %then, label %else

then:
  %x = load double, ptr %p
  %conv = sitofp i32 %k to double
  %m = fmul double %d, %conv
  %a = fadd double %x, %m
  br label %exit

else:
  %conv2 = sitofp i32 %k to double
  %m2 = fmul double %d, %conv2
  br label %exit

exit:
  %r = phi double [ %a, %then ], [ %m2, %else ]
  ret double %r
}

; The flags of the merged conversion are those both had.
; CHECK-LABEL: define float @unsigned(
; CHECK:       entry:
; CHECK:         %conv = uitofp i32 %k to float
; CHECK-NEXT:    br i1
define float @unsigned(i32 %k, i1 %c, float %d) {
entry:
  br i1 %c, label %then, label %else

then:
  %conv = uitofp nneg i32 %k to float
  %m = fmul float %d, %conv
  ret float %m

else:
  %conv2 = uitofp i32 %k to float
  %m2 = fadd float %d, %conv2
  ret float %m2
}

; Only one successor converts %k: leave it where it is.
; CHECK-LABEL: define double @one(
; CHECK:       entry:
; CHECK-NEXT:    br i1
; CHECK:       then:
; CHECK-NEXT:    sitofp
define double @one(i32 %k, i1 %c, double %d) {
entry:
  br i1 %c, label %then, label %else

then:
  %conv = sitofp i32 %k to double
  ret double %conv

else:
  ret double %d
}

; %else is also entered from %pre, where no conversion runs before it.
; CHECK-LABEL: define double @shared(
; CHECK:       entry:
; CHECK-NEXT:    br i1
; CHECK:       then:
; CHECK-NEXT:    sitofp
; CHECK:       else:
; CHECK-NEXT:    sitofp
define double @shared(i32 %k, i1 %c, i1 %c2, double %d) {
pre:
  br i1 %c2, label %entry, label %else

entry:
  br i1 %c, label %then, label %else

then:
  %conv = sitofp i32 %k to double
  ret double %conv

else:
  %conv2 = sitofp i32 %k to double
  %m = fmul double %d, %conv2
  ret double %m
}
