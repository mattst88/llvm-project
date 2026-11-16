; SimplifyCFG speculates a divide into a select whatever it costs, so the
; divide runs on the path its guard rules out.  Outside -mieee divt traps on a
; zero divisor and sqrtt on a negative operand: Bullet died of SIGFPE dividing
; by a static body's zero mass.  The divide goes back behind a branch.
; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=simplifycfg -S < %s \
; RUN:   | llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 \
; RUN:     -verify-machineinstrs | FileCheck %s

; CHECK-LABEL: inverse:
; CHECK:       cmpteq $f16, $f31, [[C:\$f[0-9]+]]
; CHECK-NEXT:  fbeq [[C]], [[DIV:\.LBB[0-9_]+]]
; CHECK:       ret
; CHECK:       [[DIV]]:
; CHECK:       divs {{.*}}, $f16,
; CHECK-NOT:   fcmov
define float @inverse(float %m) {
entry:
  %z = fcmp oeq float %m, 0.0
  br i1 %z, label %j, label %d
d:
  %q = fdiv float 1.0, %m
  br label %j
j:
  %r = phi float [ 0.0, %entry ], [ %q, %d ]
  ret float %r
}

; CHECK-LABEL: root:
; CHECK:       fb{{eq|ne}}
; CHECK:       sqrtt
; CHECK-NOT:   fcmov
; CHECK:       .end root
define double @root(double %x) {
entry:
  %n = fcmp olt double %x, 0.0
  br i1 %n, label %j, label %s
s:
  %r = call double @llvm.sqrt.f64(double %x)
  br label %j
j:
  %p = phi double [ 0.0, %entry ], [ %r, %s ]
  ret double %p
}

; A divide that something else uses is computed on both paths anyway.
; CHECK-LABEL: shared:
; CHECK:       divt
; CHECK:       fcmov
define double @shared(i1 %c, double %a, double %b, ptr %p) {
  %q = fdiv double %a, %b
  store double %q, ptr %p
  %r = select i1 %c, double %q, double 0.0
  ret double %r
}

declare double @llvm.sqrt.f64(double)

; The divide reaches the select through a compare: SMG2000's convergence test
; "rel ? e / x < eps : 1" divided 0 by 0 when rel was false.
; CHECK-LABEL: through_compare:
; CHECK-NOT:     divt
; CHECK:         blb{{[cs]}} $16,
; CHECK:         divt $f17, $f18,
; CHECK:         .end through_compare
define i1 @through_compare(i1 %rel, double %e, double %x, double %eps) {
  %d = fdiv double %e, %x
  %c = fcmp olt double %d, %eps
  %r = select i1 %rel, i1 %c, i1 true
  ret i1 %r
}

; The deferred sqrt errno check takes the square root of an operand it has
; already clamped to zero, which cannot trap, and needs no branch: one for each
; sqrt of an unrolled loop made PENNANT's equation of state 1.6% slower.
; CHECK-LABEL: clamped_sqrt:
; CHECK:         sqrtt
; CHECK:         fcmov
; CHECK-NOT:     fb
; CHECK:         .end clamped_sqrt
define double @clamped_sqrt(double %x) {
  %neg = fcmp olt double %x, 0.0
  %z = select i1 %neg, double 0.0, double %x
  %f = call double @llvm.arithmetic.fence.f64(double %z)
  %s = call double @llvm.sqrt.f64(double %f)
  %r = select i1 %neg, double 0xFFF8000000000000, double %s
  ret double %r
}

; A divide by a nonzero constant cannot trap on what a guard would test for.
; CHECK-LABEL: nonzero_divisor:
; CHECK:         divt
; CHECK:         fcmov
; CHECK-NOT:     {{^\.LBB}}
; CHECK:         .end nonzero_divisor
define double @nonzero_divisor(i1 %c, double %a) {
  %q = fdiv double %a, 3.0
  %r = select i1 %c, double %q, double 0.0
  ret double %r
}

declare double @llvm.arithmetic.fence.f64(double)

; Alpha has no instruction for ceil, so speculating it runs a library call on
; both paths: SimpleMOC's transport sweep called ceilf for every track, not
; just the ones going down.  The call goes back behind the branch.  fabs is an
; instruction and stays speculated.
; CHECK-LABEL: interval:
; CHECK:         divs
; CHECK:         {{bne|beq|blbs|blbc}} $
; CHECK:         jsr $26, ($27), ceilf
; CHECK:         .end interval
define i32 @interval(float %z, float %dz, i1 %up) {
entry:
  %div = fdiv float %z, %dz
  br i1 %up, label %j, label %down
down:
  %c = call float @llvm.ceil.f32(float %div)
  br label %j
j:
  %v = phi float [ %div, %entry ], [ %c, %down ]
  %i = fptosi float %v to i32
  ret i32 %i
}

; CHECK-LABEL: magnitude:
; CHECK-NOT:     ceilf
; CHECK:         cpys $f31,
; CHECK:         fcmov
; CHECK:         .end magnitude
define float @magnitude(float %x, i1 %neg) {
entry:
  br i1 %neg, label %a, label %j
a:
  %f = call float @llvm.fabs.f32(float %x)
  br label %j
j:
  %v = phi float [ %f, %a ], [ %x, %entry ]
  ret float %v
}

declare float @llvm.ceil.f32(float)
declare float @llvm.fabs.f32(float)
