; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; A saturating conversion clamps the operand to the range and converts it,
; and a NaN gives zero.
; CHECK-LABEL: fptosisat:
; CHECK:       fcmp,dbl,>
; CHECK:       fcmp,dbl,<
; CHECK:       fcnvfxt,dbl,sgl
; CHECK:       fcmp,dbl,?
; CHECK:       .Lfunc_end0:
define i32 @fptosisat(double %a) {
  %r = call i32 @llvm.fptosi.sat.i32.f64(double %a)
  ret i32 %r
}

; CHECK-LABEL: fptouisat:
; CHECK:       fcmp,sgl,!>=
; CHECK:       .Lfunc_end1:
define i32 @fptouisat(float %a) {
  %r = call i32 @llvm.fptoui.sat.i32.f32(float %a)
  ret i32 %r
}

; Narrow, a doubleword conversion goes out of line.
; CHECK-LABEL: fptosisat64:
; NARROW:      __fixdfdi
; WIDE:        fcnvfxt,dbl,dbl
; CHECK:       .Lfunc_end2:
define i64 @fptosisat64(double %a) {
  %r = call i64 @llvm.fptosi.sat.i64.f64(double %a)
  ret i64 %r
}

; CHECK-LABEL: fptosisat8:
; CHECK:       .Lfunc_end3:
define i8 @fptosisat8(float %a) {
  %r = call i8 @llvm.fptosi.sat.i8.f32(float %a)
  ret i8 %r
}

; An inline memset or memcpy is stores, never a call.
; CHECK-LABEL: memsetinl:
; CHECK-COUNT-16: stb %r0,
; CHECK-NOT:   memset
; CHECK:       .Lfunc_end4:
define void @memsetinl(ptr %p) {
  call void @llvm.memset.inline.p0.i32(ptr %p, i8 0, i32 16, i1 false)
  ret void
}

; CHECK-LABEL: memcpyinl:
; CHECK-COUNT-11: stb
; CHECK-NOT:   memcpy
; CHECK:       .Lfunc_end5:
define void @memcpyinl(ptr %d, ptr %s) {
  call void @llvm.memcpy.inline.p0.p0.i32(ptr %d, ptr %s, i32 11, i1 false)
  ret void
}

; Neither is read from the machine, as on the other path.
; CHECK-LABEL: getround:
; CHECK:       ldo 1(%r0), %r28
define i32 @getround() {
  %r = call i32 @llvm.get.rounding()
  ret i32 %r
}

; CHECK-LABEL: readcc:
; NARROW-DAG:  copy %r0, %r29
; CHECK-DAG:   copy %r0, %r28
define i64 @readcc() {
  %r = call i64 @llvm.readcyclecounter()
  ret i64 %r
}
