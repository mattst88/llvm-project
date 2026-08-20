; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; frexp writes an int through its pointer.  The exponent used to be promoted to
; i64 before the node became a call, which then got a quadword slot and read
; all of it back, stack garbage in the high half included.

define double @ret(double %x, ptr %p) {
; CHECK-LABEL: ret:
; CHECK:      lda $17, [[OFF:[0-9]+]]($30)
; CHECK:      jsr $26, ($27), frexp
; CHECK:      ldl ${{[0-9]+}}, [[OFF]]($30)
; CHECK:      ret
  %r = call { double, i32 } @llvm.frexp.f64.i32(double %x)
  %m = extractvalue { double, i32 } %r, 0
  %e = extractvalue { double, i32 } %r, 1
  %w = sext i32 %e to i64
  store i64 %w, ptr %p
  ret double %m
}

define float @retf(float %x, ptr %p) {
; CHECK-LABEL: retf:
; CHECK:      lda $17, [[OFF:[0-9]+]]($30)
; CHECK:      jsr $26, ($27), frexpf
; CHECK:      ldl ${{[0-9]+}}, [[OFF]]($30)
; CHECK:      ret
  %r = call { float, i32 } @llvm.frexp.f32.i32(float %x)
  %m = extractvalue { float, i32 } %r, 0
  %e = extractvalue { float, i32 } %r, 1
  %w = sext i32 %e to i64
  store i64 %w, ptr %p
  ret float %m
}

declare { double, i32 } @llvm.frexp.f64.i32(double)
declare { float, i32 } @llvm.frexp.f32.i32(float)
