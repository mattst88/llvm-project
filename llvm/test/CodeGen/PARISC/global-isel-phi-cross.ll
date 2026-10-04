; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; The loop of a floating-point atomicrmw starts from a word loaded straight
; into a floating-point register, and goes round with the word the
; compare-and-swap call returns in a general one.  The phi is in the
; floating-point file, and the returned word crosses to it through memory on
; the way round.
define float @fadd_f(ptr %p, float %v) {
  %r = atomicrmw fadd ptr %p, float %v seq_cst
  ret float %r
}

; Wide, a doubleword crosses whole.
define double @fmax_d(ptr %p, double %v) {
  %r = atomicrmw fmax ptr %p, double %v seq_cst
  ret double %r
}
