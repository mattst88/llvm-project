; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 \
; RUN:   -alpha-sched-always-reduce-latency=0 < %s | FileCheck %s --check-prefix=SRC

; Two chains, each headed by an integer-to-float conversion, feed one sum.
; The region's critical path runs through both, so the generic scheduler is
; never latency limited and leaves the second conversion after the whole of
; the first chain, where the out-of-order core cannot reach it.  Alpha weighs
; latency throughout and starts both conversions first.

; CHECK-LABEL: chains:
; CHECK:       itoft $16, [[X0:\$f[0-9]+]]
; CHECK:       itoft {{\$[0-9]+}}, [[X1:\$f[0-9]+]]
; CHECK-NEXT:  cvtqt [[X0]], [[X0]]
; CHECK-NEXT:  cvtqt [[X1]], [[X1]]
; CHECK-NEXT:  mult

; SRC-LABEL:   chains:
; SRC:         cvtqt
; SRC-COUNT-4: {{mult|addt}}
; SRC:         itoft
; SRC-NEXT:    cvtqt

define double @chains(i64 %i, double %a, double %b, double %c) {
  %i1 = add i64 %i, 1
  %x0 = sitofp i64 %i to double
  %s0 = fmul double %x0, %a
  %p0 = fmul double %s0, %b
  %q0 = fadd double %p0, %c
  %r0 = fmul double %q0, %s0
  %t0 = fadd double %r0, %c
  %x1 = sitofp i64 %i1 to double
  %s1 = fmul double %x1, %a
  %p1 = fmul double %s1, %b
  %q1 = fadd double %p1, %c
  %r1 = fmul double %q1, %s1
  %t1 = fadd double %r1, %t0
  ret double %t1
}
