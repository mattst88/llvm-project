; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev4 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev5 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 -O2 < %s | FileCheck %s

; Each processor generation has its own scheduling model (21064/EV4,
; 21164/EV5, 21264/EV6), and the ordering is the whole point here, so these are
; ordered checks.  Order-independent ones would let the test pass with no
; scheduling model at all.
;
; The in-order generations issue a long-latency operation first and fill the
; shadow behind it with the independent work.  The 21264 is out of order, but
; its post-RA MachineScheduler still starts the longest chain first so that
; the integer queue does not fill with its dependents.

; CHECK-LABEL: imul_hide:
; CHECK:        %bb.0:
; CHECK-NEXT:   mulq
; CHECK-NEXT:   addq $19, $20,
; CHECK:        ret
define i64 @imul_hide(i64 %a, i64 %b, i64 %c, i64 %d, i64 %e) {
  %m = mul i64 %a, %b
  %s = add i64 %m, %c
  %t = add i64 %d, %e
  %r = add i64 %s, %t
  ret i64 %r
}

; A 32-bit multiply takes the multiplier just as a 64-bit one does, so the
; scheduler starts it first rather than leaving it behind the independent adds.
; An unmapped mull would be modelled as a one-cycle operate with no functional
; unit, which is what that ordering would say.
; CHECK-LABEL: imul32_hide:
; CHECK:        %bb.0:
; CHECK-NEXT:   mull
; CHECK-NEXT:   addq
; CHECK:        ret
define i64 @imul32_hide(i32 %a, i32 %b, i64 %x, i64 %y) {
  %m = mul i32 %a, %b
  %s = sext i32 %m to i64
  %p = add i64 %x, %y
  %q = add i64 %p, %x
  %r = add i64 %s, %q
  ret i64 %r
}

; CHECK-LABEL: fdiv_hide:
; CHECK:        %bb.0:
; CHECK-NEXT:   divt
; CHECK-NEXT:   addt
; CHECK:        ret
define double @fdiv_hide(double %a, double %b, double %c, double %d) {
  %q = fdiv double %a, %b
  %s = fadd double %c, %d
  %r = fadd double %q, %s
  ret double %r
}
