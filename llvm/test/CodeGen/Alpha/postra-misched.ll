; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 -O2 < %s | FileCheck %s

; The 21264 issues out of order, but only from a 20-entry integer queue (15 for
; floating point), and a queue full of instructions waiting on one chain
; stalls the map stage.  The post-RA MachineScheduler interleaves independent
; chains so that both are in flight; the selection DAG scheduler leaves them
; one after the other, as AES's table lookups were.

; CHECK-LABEL: chase:
; CHECK:      ldq $[[A:[0-9]+]], 0($16)
; CHECK-NEXT: ldq $[[B:[0-9]+]], 0($17)
; CHECK-NEXT: ldq $[[A]], 0($[[A]])
; CHECK-NEXT: ldq $[[B]], 0($[[B]])
; CHECK-NEXT: ldq $[[A]], 0($[[A]])
; CHECK-NEXT: ldq $[[B]], 0($[[B]])
; CHECK-NEXT: addq
define i64 @chase(ptr %p, ptr %q) {
  %a1 = load ptr, ptr %p
  %a2 = load ptr, ptr %a1
  %a3 = load i64, ptr %a2
  %b1 = load ptr, ptr %q
  %b2 = load ptr, ptr %b1
  %b3 = load i64, ptr %b2
  %r = add i64 %a3, %b3
  ret i64 %r
}

; CHECK-LABEL: fchains:
; CHECK:      mult $f16, $f16, $f[[A:[0-9]+]]
; CHECK-NEXT: mult $f17, $f18, $f[[B:[0-9]+]]
; CHECK-NEXT: mult $f[[A]], $f16, $f[[A]]
; CHECK-NEXT: mult $f[[B]], $f19, $f[[B]]
; CHECK-NEXT: mult $f[[A]], $f16, $f[[A]]
; CHECK-NEXT: mult $f[[B]], $f18, $f[[B]]
; CHECK-NEXT: addt
define double @fchains(double %a, double %b, double %c, double %d) {
  %a1 = fmul double %a, %a
  %a2 = fmul double %a1, %a
  %a3 = fmul double %a2, %a
  %b1 = fmul double %b, %c
  %b2 = fmul double %b1, %d
  %b3 = fmul double %b2, %c
  %r = fadd double %a3, %b3
  ret double %r
}
