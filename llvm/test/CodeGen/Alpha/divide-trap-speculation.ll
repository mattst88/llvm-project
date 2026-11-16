; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -mattr=+ieee -O2 < %s \
; RUN:   | FileCheck %s --check-prefix=IEEE

; divt traps on a zero divisor, and on 0/0, unless it is completed in
; software, as it is under -mieee.  A divide the program runs only behind a
; test stays behind it.

; Two blocks under the same condition divide the same values.  MachineCSE's
; PRE would merge them into their dominator, which runs the divide whatever
; the condition; CLAMR's calc_finite_difference died there with SIGFPE.
; CHECK-LABEL: pre:
; CHECK-NOT:     divt
; CHECK:         blb{{[cs]}} $16,
; CHECK:         divt $f17, $f18,
; CHECK:         divt $f17, $f18,
; CHECK:         .end pre
; IEEE-LABEL:  pre:
; IEEE:          divt/su $f17, $f18,
; IEEE-NOT:      divt
; IEEE:          .end pre
define double @pre(i1 %c, double %u, double %h, ptr %p) {
entry:
  br i1 %c, label %a, label %mid

a:
  %d1 = fdiv double %u, %h
  store double %d1, ptr %p
  br label %mid

mid:
  %x = phi double [ %d1, %a ], [ 1.0, %entry ]
  store volatile double %x, ptr %p
  br i1 %c, label %b, label %out

b:
  %d2 = fdiv double %u, %h
  %y = fadd double %d2, %x
  br label %out

out:
  %r = phi double [ %y, %b ], [ %x, %mid ]
  ret double %r
}

; A loop-invariant divide behind a test of its divisor stays behind it;
; MachineLICM would otherwise hoist it out of the loop for its latency.
; CHECK-LABEL: guarded_invariant:
; CHECK-NOT:     divt
; CHECK:         # %loop
; CHECK:         divt $f16, $f17,
; CHECK:         .end guarded_invariant
; IEEE-LABEL:  guarded_invariant:
; IEEE:          divt/su $f16, $f17,
; IEEE:          # %loop
; IEEE-NOT:      divt
; IEEE:          .end guarded_invariant
define void @guarded_invariant(double %x, double %y, ptr %p, ptr %q, i64 %n) {
entry:
  %ok = fcmp one double %y, 0.0
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %latch ]
  %qi = getelementptr i64, ptr %q, i64 %i
  %v = load volatile i64, ptr %qi
  %c = icmp ne i64 %v, 0
  %go = and i1 %c, %ok
  br i1 %go, label %then, label %latch

then:
  %s = fdiv double %x, %y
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
