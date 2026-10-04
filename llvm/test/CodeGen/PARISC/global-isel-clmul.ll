; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; A word's carry-less multiply keeps one bit of each nibble of each operand
; in four ways, so that a carry lands in a hole, and multiplies each way of
; one by each of the other: sixteen xmpyu.
define i32 @c32(i32 %a, i32 %b) {
  %r = call i32 @llvm.clmul.i32(i32 %a, i32 %b)
  ret i32 %r
}

; A doubleword multiply is three xmpyu.
define i64 @c64(i64 %a, i64 %b) {
  %r = call i64 @llvm.clmul.i64(i64 %a, i64 %b)
  ret i64 %r
}

; A byte's is a multiply by each bit of the multiplier.
define i8 @c8(i8 %a, i8 %b) {
  %r = call i8 @llvm.clmul.i8(i8 %a, i8 %b)
  ret i8 %r
}

define i16 @c16(i16 %a, i16 %b) {
  %r = call i16 @llvm.clmul.i16(i16 %a, i16 %b)
  ret i16 %r
}

; A multiplier of 2^N-1 ones is a prefix XOR of the multiplicand.
define i32 @cmask(i32 %a) {
  %r = call i32 @llvm.clmul.i32(i32 %a, i32 255)
  ret i32 %r
}

define i32 @cones(i32 %a) {
  %r = call i32 @llvm.clmul.i32(i32 %a, i32 -1)
  ret i32 %r
}
