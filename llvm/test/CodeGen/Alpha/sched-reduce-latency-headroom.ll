; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 \
; RUN:   -alpha-sched-reduce-latency-headroom=0 < %s \
; RUN:   | FileCheck %s --check-prefix=NOHEAD

; Sixteen independent floating-point chains in one loop body.  Weighing
; latency throughout hoists every chain's loads, and the pressure heuristics
; act only once the FP registers are all taken, too late to avoid spilling.
; Alpha stops weighing latency while fewer than four registers are free.

; CHECK-LABEL: chains:
; CHECK:       Loop Header
; CHECK-NOT:   Folded {{Spill|Reload}}
; CHECK:       bne

; NOHEAD-LABEL: chains:
; NOHEAD:       Loop Header
; NOHEAD:       Folded Spill
; NOHEAD:       bne

define void @chains(ptr noalias %p, ptr noalias %q, i64 %n) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %pa = getelementptr double, ptr %p, i64 %i
  %qa = getelementptr double, ptr %q, i64 %i
  %a0 = getelementptr double, ptr %pa, i64 0
  %x0 = load double, ptr %a0
  %c0 = getelementptr double, ptr %pa, i64 1
  %y0 = load double, ptr %c0
  %m0 = fmul double %x0, %y0
  %s0 = fadd double %m0, %x0
  %t0 = fmul double %s0, %y0
  %b0 = getelementptr double, ptr %qa, i64 0
  store double %t0, ptr %b0
  %a1 = getelementptr double, ptr %pa, i64 2
  %x1 = load double, ptr %a1
  %c1 = getelementptr double, ptr %pa, i64 3
  %y1 = load double, ptr %c1
  %m1 = fmul double %x1, %y1
  %s1 = fadd double %m1, %x1
  %t1 = fmul double %s1, %y1
  %b1 = getelementptr double, ptr %qa, i64 1
  store double %t1, ptr %b1
  %a2 = getelementptr double, ptr %pa, i64 4
  %x2 = load double, ptr %a2
  %c2 = getelementptr double, ptr %pa, i64 5
  %y2 = load double, ptr %c2
  %m2 = fmul double %x2, %y2
  %s2 = fadd double %m2, %x2
  %t2 = fmul double %s2, %y2
  %b2 = getelementptr double, ptr %qa, i64 2
  store double %t2, ptr %b2
  %a3 = getelementptr double, ptr %pa, i64 6
  %x3 = load double, ptr %a3
  %c3 = getelementptr double, ptr %pa, i64 7
  %y3 = load double, ptr %c3
  %m3 = fmul double %x3, %y3
  %s3 = fadd double %m3, %x3
  %t3 = fmul double %s3, %y3
  %b3 = getelementptr double, ptr %qa, i64 3
  store double %t3, ptr %b3
  %a4 = getelementptr double, ptr %pa, i64 8
  %x4 = load double, ptr %a4
  %c4 = getelementptr double, ptr %pa, i64 9
  %y4 = load double, ptr %c4
  %m4 = fmul double %x4, %y4
  %s4 = fadd double %m4, %x4
  %t4 = fmul double %s4, %y4
  %b4 = getelementptr double, ptr %qa, i64 4
  store double %t4, ptr %b4
  %a5 = getelementptr double, ptr %pa, i64 10
  %x5 = load double, ptr %a5
  %c5 = getelementptr double, ptr %pa, i64 11
  %y5 = load double, ptr %c5
  %m5 = fmul double %x5, %y5
  %s5 = fadd double %m5, %x5
  %t5 = fmul double %s5, %y5
  %b5 = getelementptr double, ptr %qa, i64 5
  store double %t5, ptr %b5
  %a6 = getelementptr double, ptr %pa, i64 12
  %x6 = load double, ptr %a6
  %c6 = getelementptr double, ptr %pa, i64 13
  %y6 = load double, ptr %c6
  %m6 = fmul double %x6, %y6
  %s6 = fadd double %m6, %x6
  %t6 = fmul double %s6, %y6
  %b6 = getelementptr double, ptr %qa, i64 6
  store double %t6, ptr %b6
  %a7 = getelementptr double, ptr %pa, i64 14
  %x7 = load double, ptr %a7
  %c7 = getelementptr double, ptr %pa, i64 15
  %y7 = load double, ptr %c7
  %m7 = fmul double %x7, %y7
  %s7 = fadd double %m7, %x7
  %t7 = fmul double %s7, %y7
  %b7 = getelementptr double, ptr %qa, i64 7
  store double %t7, ptr %b7
  %a8 = getelementptr double, ptr %pa, i64 16
  %x8 = load double, ptr %a8
  %c8 = getelementptr double, ptr %pa, i64 17
  %y8 = load double, ptr %c8
  %m8 = fmul double %x8, %y8
  %s8 = fadd double %m8, %x8
  %t8 = fmul double %s8, %y8
  %b8 = getelementptr double, ptr %qa, i64 8
  store double %t8, ptr %b8
  %a9 = getelementptr double, ptr %pa, i64 18
  %x9 = load double, ptr %a9
  %c9 = getelementptr double, ptr %pa, i64 19
  %y9 = load double, ptr %c9
  %m9 = fmul double %x9, %y9
  %s9 = fadd double %m9, %x9
  %t9 = fmul double %s9, %y9
  %b9 = getelementptr double, ptr %qa, i64 9
  store double %t9, ptr %b9
  %a10 = getelementptr double, ptr %pa, i64 20
  %x10 = load double, ptr %a10
  %c10 = getelementptr double, ptr %pa, i64 21
  %y10 = load double, ptr %c10
  %m10 = fmul double %x10, %y10
  %s10 = fadd double %m10, %x10
  %t10 = fmul double %s10, %y10
  %b10 = getelementptr double, ptr %qa, i64 10
  store double %t10, ptr %b10
  %a11 = getelementptr double, ptr %pa, i64 22
  %x11 = load double, ptr %a11
  %c11 = getelementptr double, ptr %pa, i64 23
  %y11 = load double, ptr %c11
  %m11 = fmul double %x11, %y11
  %s11 = fadd double %m11, %x11
  %t11 = fmul double %s11, %y11
  %b11 = getelementptr double, ptr %qa, i64 11
  store double %t11, ptr %b11
  %a12 = getelementptr double, ptr %pa, i64 24
  %x12 = load double, ptr %a12
  %c12 = getelementptr double, ptr %pa, i64 25
  %y12 = load double, ptr %c12
  %m12 = fmul double %x12, %y12
  %s12 = fadd double %m12, %x12
  %t12 = fmul double %s12, %y12
  %b12 = getelementptr double, ptr %qa, i64 12
  store double %t12, ptr %b12
  %a13 = getelementptr double, ptr %pa, i64 26
  %x13 = load double, ptr %a13
  %c13 = getelementptr double, ptr %pa, i64 27
  %y13 = load double, ptr %c13
  %m13 = fmul double %x13, %y13
  %s13 = fadd double %m13, %x13
  %t13 = fmul double %s13, %y13
  %b13 = getelementptr double, ptr %qa, i64 13
  store double %t13, ptr %b13
  %a14 = getelementptr double, ptr %pa, i64 28
  %x14 = load double, ptr %a14
  %c14 = getelementptr double, ptr %pa, i64 29
  %y14 = load double, ptr %c14
  %m14 = fmul double %x14, %y14
  %s14 = fadd double %m14, %x14
  %t14 = fmul double %s14, %y14
  %b14 = getelementptr double, ptr %qa, i64 14
  store double %t14, ptr %b14
  %a15 = getelementptr double, ptr %pa, i64 30
  %x15 = load double, ptr %a15
  %c15 = getelementptr double, ptr %pa, i64 31
  %y15 = load double, ptr %c15
  %m15 = fmul double %x15, %y15
  %s15 = fadd double %m15, %x15
  %t15 = fmul double %s15, %y15
  %b15 = getelementptr double, ptr %qa, i64 15
  store double %t15, ptr %b15
  %i.next = add i64 %i, 32
  %c = icmp ult i64 %i.next, %n
  br i1 %c, label %loop, label %exit
exit:
  ret void
}
