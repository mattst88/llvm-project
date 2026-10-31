; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; In narrow mode an i64 converts inline through an FP register.

define double @from_i64(i64 %x) {
; CHECK-LABEL: from_i64:
; CHECK-NOT:   __floatdidf
; CHECK:       fcnvxf,dbl,dbl
  %r = sitofp i64 %x to double
  ret double %r
}

define float @from_i64_f(i64 %x) {
; CHECK-LABEL: from_i64_f:
; CHECK-NOT:   __floatdisf
; CHECK:       fcnvxf,dbl,sgl
  %r = sitofp i64 %x to float
  ret float %r
}

define i64 @to_i64(double %x) {
; CHECK-LABEL: to_i64:
; CHECK-NOT:   __fixdfdi
; CHECK:       fcnvfxt,dbl,dbl
; CHECK:       ldw
; CHECK:       ldw
  %r = fptosi double %x to i64
  ret i64 %r
}

define i64 @to_i64_f(float %x) {
; CHECK-LABEL: to_i64_f:
; CHECK-NOT:   __fixsfdi
; CHECK:       fcnvfxt,sgl,dbl
  %r = fptosi float %x to i64
  ret i64 %r
}

; FP stores can be indexed.
define void @indexed(ptr %p, i32 %i, double %v) {
; CHECK-LABEL: indexed:
; CHECK:       fstdx,s {{.*}}, %r25(%r26)
  %q = getelementptr double, ptr %p, i32 %i
  store double %v, ptr %q
  ret void
}
