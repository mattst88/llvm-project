; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; The generic fminimum and fmaximum expansion tells -0.0 from +0.0 by
; reinterpreting the operand as an integer of its own width, and Alpha has no
; i32, so the float intrinsics aborted in the legalizer.  They are done in
; double, which a float register already holds, and narrowed back.

define float @min(float %a, float %b) {
; CHECK-LABEL: min:
; CHECK:     cmptlt $f{{[0-9]+}}, $f{{[0-9]+}}, $f{{[0-9]+}}
; CHECK:     stt $f{{[0-9]+}}, {{[0-9]+}}($30)
; CHECK:     cvtts $f{{[0-9]+}}, $f0
; CHECK:     ret
  %r = call float @llvm.minimum.f32(float %a, float %b)
  ret float %r
}

define float @max(float %a, float %b) {
; CHECK-LABEL: max:
; CHECK:     cmptlt $f{{[0-9]+}}, $f{{[0-9]+}}, $f{{[0-9]+}}
; CHECK:     stt $f{{[0-9]+}}, {{[0-9]+}}($30)
; CHECK:     cvtts $f{{[0-9]+}}, $f0
; CHECK:     ret
  %r = call float @llvm.maximum.f32(float %a, float %b)
  ret float %r
}

declare float @llvm.minimum.f32(float, float)
declare float @llvm.maximum.f32(float, float)
