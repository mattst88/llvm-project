; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 -o /dev/null < %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O0 -o /dev/null < %s

; PA-RISC 1.x has no bit-count, byte-swap or rotate instruction.  Each is
; shifts and masks, as the SelectionDAG path expands them, and a value wider
; than a register is done a register at a time.

; A byte's count needs no multiply to sum its bytes.
define i8 @ctpop8(i8 %a) {
  %r = call i8 @llvm.ctpop.i8(i8 %a)
  ret i8 %r
}

; Narrow, a doubleword's count is its words' counts added.  Each word sums
; its bytes by a multiply by 0x01010101, which is shifts and adds.
define i64 @ctpop64(i64 %a) {
  %r = call i64 @llvm.ctpop.i64(i64 %a)
  ret i64 %r
}

define i32 @ctlz32(i32 %a) {
  %r = call i32 @llvm.ctlz.i32(i32 %a, i1 false)
  ret i32 %r
}

define i32 @bswap32(i32 %a) {
  %r = call i32 @llvm.bswap.i32(i32 %a)
  ret i32 %r
}

define i16 @bitrev16(i16 %a) {
  %r = call i16 @llvm.bitreverse.i16(i16 %a)
  ret i16 %r
}

; A left rotate is a right one by the negated amount: shd of a with itself.
define i32 @rotl32(i32 %a, i32 %c) {
  %r = call i32 @llvm.fshl.i32(i32 %a, i32 %a, i32 %c)
  ret i32 %r
}

; Narrow, the amount's bit 5 picks three adjacent words of a:b and each word
; of the result is a word funnel shift of a neighbouring pair.  The amount is
; the third doubleword argument, on the stack.
; Wide, the left shift is a right one by the complement of a pair already
; shifted right by one.
define i64 @fshl64(i64 %a, i64 %b, i64 %c) {
  %r = call i64 @llvm.fshl.i64(i64 %a, i64 %b, i64 %c)
  ret i64 %r
}

; A constant amount picks the words outright; by a multiple of 32 they are
; the result.  The high word of a doubleword argument is in the odd register.
define i64 @fshr64_32(i64 %a, i64 %b) {
  %r = call i64 @llvm.fshr.i64(i64 %a, i64 %b, i64 32)
  ret i64 %r
}

define i64 @fshr64_64(i64 %a, i64 %b) {
  %r = call i64 @llvm.fshr.i64(i64 %a, i64 %b, i64 64)
  ret i64 %r
}

define i64 @fshl64_35(i64 %a, i64 %b) {
  %r = call i64 @llvm.fshl.i64(i64 %a, i64 %b, i64 35)
  ret i64 %r
}

define i64 @rotr64(i64 %a, i64 %c) {
  %r = call i64 @llvm.fshr.i64(i64 %a, i64 %a, i64 %c)
  ret i64 %r
}
