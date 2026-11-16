; SimplifyCFG speculates an fadd onto a phi that is undef on the path that
; throws the sum away.  The undefined register holds whatever an earlier
; instruction left there, often a pointer whose bits read as a denormal, and
; outside -mieee addt traps on a denormal operand: Olden/power died of SIGFPE
; computing a value it never used.  An undefined FP register is given a zero.
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -verify-machineinstrs \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O0 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=O0

declare double @g()

; The sum is computed on both paths, so the path from entry gives the phi's
; register a zero.
; CHECK-LABEL: speculated_fadd:
; CHECK:       cpys $f31, $f31, [[P:\$f[0-9]+]]
; CHECK:       addt [[P]], $f{{[0-9]+}}, $f{{[0-9]+}}
; CHECK:       fcmovne
; O0-LABEL:    speculated_fadd:
; O0:          cpys $f31, $f31,
define double @speculated_fadd(i1 %c, double %t) {
entry:
  br i1 %c, label %a, label %j
a:
  %v = call double @g()
  br label %j
j:
  %p = phi double [ %v, %a ], [ undef, %entry ]
  %s = fadd double %p, %t
  %r = select i1 %c, double %s, double %t
  ret double %r
}
