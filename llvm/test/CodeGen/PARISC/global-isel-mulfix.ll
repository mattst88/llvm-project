; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; A fixed-point multiply is a multiply at twice the width, shifted by the
; scale.  A word's is a doubleword multiply of two extended words: one xmpyu,
; whose high word a signed one corrects by each operand's sign times the other.
define i32 @smulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; An unsigned one needs no correction.
define i32 @umulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; A saturating one clamps the shifted product to the word's range.
define i32 @smulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

define i32 @umulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; No scale is a plain multiply.
define i32 @smulfix0(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.i32(i32 %a, i32 %b, i32 0)
  ret i32 %r
}

; A halfword's is a word's multiply.
define i16 @smulfix16(i16 %a, i16 %b) {
  %r = call i16 @llvm.smul.fix.i16(i16 %a, i16 %b, i32 3)
  ret i16 %r
}

; Wide, a doubleword's is __multi3.
define i64 @smulfix64(i64 %a, i64 %b) {
  %r = call i64 @llvm.smul.fix.i64(i64 %a, i64 %b, i32 5)
  ret i64 %r
}
