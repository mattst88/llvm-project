; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; The loop of a floating-point atomicrmw starts from a word loaded straight
; into a floating-point register, and goes round with the word the
; compare-and-swap call returns in a general one.  The phi is in the
; floating-point file, and the returned word crosses to it through memory on
; the way round.
; CHECK-LABEL: fadd_f:
; CHECK:       fldws 0(%r{{[0-9]+}}), [[V:%fr[0-9]+L]]
; CHECK:       .LBB0_1:
; CHECK:       fadd,sgl [[V]],
; NARROW:      bl __sync_val_compare_and_swap_4, %r2
; WIDE:        b,l __sync_val_compare_and_swap_4, %r2
; NARROW:      stw %r28, -16(%r30)
; NARROW-NEXT: xor
; NARROW-NEXT: comb,<> {{.*}}, .LBB0_1
; NARROW-NEXT: fldws -16(%r30), [[V]]
; WIDE:        stw %r28, [[O:-[0-9]+]](%r30)
; WIDE-NEXT:   xor
; WIDE-NEXT:   cmpb,*<> {{.*}}, .LBB0_1
; WIDE-NEXT:   fldw [[O]](%r30), [[V]]
; CHECK:       .Lfunc_end0:
define float @fadd_f(ptr %p, float %v) {
  %r = atomicrmw fadd ptr %p, float %v seq_cst
  ret float %r
}

; Wide, a doubleword crosses whole.
; CHECK-LABEL: fmax_d:
; WIDE:        fldds 0(%r{{[0-9]+}}), [[D:%fr[0-9]+]]
; WIDE:        .LBB1_1:
; WIDE:        b,l __sync_val_compare_and_swap_8, %r2
; WIDE:        std %r28, [[O:-[0-9]+]](%r30)
; WIDE-NEXT:   xor
; WIDE-NEXT:   cmpb,*<> {{.*}}, .LBB1_1
; WIDE-NEXT:   fldd [[O]](%r30), [[D]]
; NARROW:      .LBB1_{{[0-9]+}}:
; CHECK:       .Lfunc_end1:
define double @fmax_d(ptr %p, double %v) {
  %r = atomicrmw fmax ptr %p, double %v seq_cst
  ret double %r
}
