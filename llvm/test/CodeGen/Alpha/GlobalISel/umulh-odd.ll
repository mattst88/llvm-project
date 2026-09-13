; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The overflow check of an unsigned multiply is the high half of the product,
; and the rule for that clamped every width to a quadword.  The helper cannot
; widen a high multiply at all and splits only a multiple of a quadword, so
; any other width could not be legalized.  It is lowered to a full multiply at
; twice the width and a shift.

define i1 @umulo8(i8 %a, i8 %b) {
; CHECK-LABEL: umulo8:
; CHECK:      mulq
; CHECK-NOT:  umulh
; CHECK:      ret
  %m = call { i8, i1 } @llvm.umul.with.overflow.i8(i8 %a, i8 %b)
  %o = extractvalue { i8, i1 } %m, 1
  ret i1 %o
}

define i1 @umulo32(i32 %a, i32 %b) {
; CHECK-LABEL: umulo32:
; CHECK:      mulq
; CHECK-NOT:  umulh
; CHECK:      ret
  %m = call { i32, i1 } @llvm.umul.with.overflow.i32(i32 %a, i32 %b)
  %o = extractvalue { i32, i1 } %m, 1
  ret i1 %o
}

; A quadword is the instruction.
define i1 @umulo64(i64 %a, i64 %b) {
; CHECK-LABEL: umulo64:
; CHECK:      umulh
  %m = call { i64, i1 } @llvm.umul.with.overflow.i64(i64 %a, i64 %b)
  %o = extractvalue { i64, i1 } %m, 1
  ret i1 %o
}

define i1 @umulo65(i65 %a, i65 %b) {
; CHECK-LABEL: umulo65:
; CHECK:      umulh
; CHECK:      ret
  %m = call { i65, i1 } @llvm.umul.with.overflow.i65(i65 %a, i65 %b)
  %o = extractvalue { i65, i1 } %m, 1
  ret i1 %o
}

declare { i8, i1 } @llvm.umul.with.overflow.i8(i8, i8)
declare { i32, i1 } @llvm.umul.with.overflow.i32(i32, i32)
declare { i64, i1 } @llvm.umul.with.overflow.i64(i64, i64)
declare { i65, i1 } @llvm.umul.with.overflow.i65(i65, i65)
