; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -mcpu=pa8700 < %s | FileCheck %s

; A multiply is a trip through memory and the FP unit: no xmpyu, no $$mulI.
define i32 @pop32(i32 %x) nounwind {
; CHECK-LABEL: pop32:
; CHECK-NOT:     {{xmpyu|mulI}}
; CHECK:         .size pop32
  %r = call i32 @llvm.ctpop.i32(i32 %x)
  ret i32 %r
}

define i32 @clz32(i32 %x) nounwind {
; CHECK-LABEL: clz32:
; CHECK-NOT:     {{xmpyu|mulI}}
; CHECK:         .size clz32
  %r = call i32 @llvm.ctlz.i32(i32 %x, i1 true)
  ret i32 %r
}

define i32 @ctz32(i32 %x) nounwind {
; CHECK-LABEL: ctz32:
; CHECK-NOT:     {{xmpyu|mulI}}
; CHECK:         .size ctz32
  %r = call i32 @llvm.cttz.i32(i32 %x, i1 true)
  ret i32 %r
}

define i64 @pop64(i64 %x) nounwind {
; CHECK-LABEL: pop64:
; CHECK-NOT:     {{xmpyu|mulI}}
; CHECK:         .size pop64
  %r = call i64 @llvm.ctpop.i64(i64 %x)
  ret i64 %r
}
