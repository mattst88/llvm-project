; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -O2 \
; RUN:   -parisc-fp-reload-distance=0 < %s | FileCheck %s --check-prefix=OFF

; The temporary of an integer to FP move aliases no IR memory, and the store
; into it runs ahead of work placed before it, away from the load that reads it.
define double @convert(i32 %a, ptr %p) {
; CHECK-LABEL: convert:
; CHECK:       stw %r26, -16(%r30)
; CHECK-NEXT:  fldds 0(%r25), %fr4
; CHECK-NEXT:  fldws -16(%r30), %fr5L
; OFF-LABEL:   convert:
; OFF:         fldds 0(%r25), %fr4
; OFF-NEXT:    stw %r26, -16(%r30)
; OFF-NEXT:    fldws -16(%r30), %fr5L
  %c = load double, ptr %p
  %d = sitofp i32 %a to double
  %m = fmul double %c, %d
  ret double %m
}
