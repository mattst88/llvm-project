; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 < %s -o /dev/null

; A word's fixed-point multiply takes both words of one xmpyu product, the
; signed high word corrected by each operand the other's sign bit selects,
; and shifts them together.

define i32 @smulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

define i32 @umulfix(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; The high word decides the saturation.
define i32 @smulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.smul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

define i32 @umulfixsat(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.sat.i32(i32 %a, i32 %b, i32 4)
  ret i32 %r
}

; A scale of the width is the high word.
define i32 @umulfix32(i32 %a, i32 %b) {
  %r = call i32 @llvm.umul.fix.i32(i32 %a, i32 %b, i32 32)
  ret i32 %r
}
