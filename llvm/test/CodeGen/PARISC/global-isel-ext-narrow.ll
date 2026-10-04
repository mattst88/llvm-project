; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 < %s -o /dev/null

; Narrow, an extension to a doubleword extends to a word and adds a word of
; zeros or of the sign.  A carry is a bit, which could not be put together
; into a word a bit at a time.

define i64 @uaddo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.uadd.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = zext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

define i64 @usubo_i64(i64 %a, i64 %b) {
  %s = call {i64, i1} @llvm.usub.with.overflow.i64(i64 %a, i64 %b)
  %v = extractvalue {i64, i1} %s, 0
  %o = extractvalue {i64, i1} %s, 1
  %z = sext i1 %o to i64
  %r = xor i64 %v, %z
  ret i64 %r
}

define i64 @s8(i8 %a) {
  %r = sext i8 %a to i64
  ret i64 %r
}

define i128 @z32_128(i32 %a) {
  %r = zext i32 %a to i128
  ret i128 %r
}
