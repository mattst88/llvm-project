; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -verify-machineinstrs < %s | FileCheck %s

; The fixed transfer slot at -16(%sp) is a doubleword, so two word transfers
; in flight together take a word of it each, and a leaf needs no frame for
; them: a word divide's two operands both go to the FP unit at once.
; CHECK-LABEL: two_words:
; CHECK-NOT: ldo {{[0-9]+}}(%r30), %r30
; CHECK-DAG: stw %r26, -16(%r30)
; CHECK-DAG: stw %r25, -12(%r30)
; CHECK-DAG: fldws -16(%r30), [[A:%fr[0-9]+L]]
; CHECK-DAG: fldws -12(%r30), [[B:%fr[0-9]+L]]
; CHECK: fcnvxf,sgl,dbl
; CHECK-NOT: ldo {{[0-9]+}}(%r30), %r30
; CHECK: .Lfunc_end
define double @two_words(i32 %a, i32 %b) {
  %x = sitofp i32 %a to double
  %y = sitofp i32 %b to double
  %q = fdiv double %x, %y
  ret double %q
}

; A third word's transfer takes whichever word has been read: the first.
; CHECK-LABEL: three_words:
; CHECK-NOT: ldo {{[0-9]+}}(%r30), %r30
; CHECK: stw %r26, -16(%r30)
; CHECK-NEXT: stw %r25, -12(%r30)
; CHECK-NEXT: fldws -16(%r30)
; CHECK-NEXT: stw %r24, -16(%r30)
; CHECK: fldws -12(%r30)
; CHECK: fldws -16(%r30)
; CHECK-NOT: ldo {{[0-9]+}}(%r30), %r30
; CHECK: .Lfunc_end
define double @three_words(i32 %a, i32 %b, i32 %c) {
  %x = sitofp i32 %a to double
  %y = sitofp i32 %b to double
  %z = sitofp i32 %c to double
  %q = fdiv double %x, %y
  %r = fdiv double %q, %z
  ret double %r
}
