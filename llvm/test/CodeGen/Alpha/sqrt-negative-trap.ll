; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 -global-isel \
; RUN:   -global-isel-abort=2 < %s | FileCheck %s --check-prefix=GISEL
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -mattr=+ieee -O2 < %s \
; RUN:   | FileCheck %s --check-prefix=IEEE

; sqrtt traps on a negative argument unless it is completed in software, as it
; is under -mieee.  sqrt(-1) must return a NaN and set errno, so the expansion
; of a sqrt call that may set errno tests the argument before sqrtt runs, as
; gcc does, rather than testing sqrtt's result for a NaN.

; CHECK-LABEL: errno_sqrt:
; CHECK-NOT:     sqrtt
; CHECK:         cmptle $f31, $f16, [[C:\$f[0-9]+]]
; CHECK-NEXT:    fbeq [[C]], [[CALL:\.LBB[0-9_]+]]
; CHECK:         sqrtt $f16, $f0
; CHECK:       [[CALL]]:
; CHECK:         jsr $26, ($27), sqrt
; IEEE-LABEL:  errno_sqrt:
; IEEE:          sqrtt/su $f16, [[R:\$f[0-9]+]]
; IEEE:          cmptun/su [[R]], [[R]]
define double @errno_sqrt(double %x) {
  %r = call double @sqrt(double %x)
  ret double %r
}

; A loop-invariant sqrtt that only runs when its argument is not negative
; stays behind that test; MachineLICM would otherwise hoist it out of the loop
; for its latency.
; CHECK-LABEL: guarded_invariant:
; CHECK-NOT:     sqrtt
; CHECK:         Inner Loop Header
; CHECK:         cmptle $f31, $f16, [[C:\$f[0-9]+]]
; CHECK-NEXT:    fbeq [[C]],
; CHECK-NOT:     {{^\.LBB}}
; CHECK:         sqrtt $f16,
; GISEL-LABEL: guarded_invariant:
; GISEL-NOT:     sqrtt
; GISEL:         Inner Loop Header
; GISEL:         sqrtt $f16,
; GISEL:         .end guarded_invariant
; IEEE-LABEL:  guarded_invariant:
; IEEE:          sqrtt/su $f16,
; IEEE:          Inner Loop Header
; IEEE-NOT:      sqrtt
; IEEE:          ret
define void @guarded_invariant(double %x, ptr %p, ptr %q, i64 %n) {
entry:
  %ok = fcmp oge double %x, 0.0
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %latch ]
  %qi = getelementptr i64, ptr %q, i64 %i
  %v = load volatile i64, ptr %qi
  %c = icmp ne i64 %v, 0
  %go = and i1 %c, %ok
  br i1 %go, label %then, label %latch

then:
  %s = call double @llvm.sqrt.f64(double %x)
  %pi = getelementptr double, ptr %p, i64 %i
  store double %s, ptr %pi
  br label %latch

latch:
  %i.next = add i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

declare double @sqrt(double)
declare double @llvm.sqrt.f64(double)
