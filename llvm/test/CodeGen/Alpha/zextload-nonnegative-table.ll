; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s

; A zero-extended longword is ldl and a zapnot of the low four bytes.  Where
; the longword comes from a constant table that holds nothing at or above
; 2^31 -- zstd's BIT_mask[], say -- ldl's sign extension gives the same value
; and the zapnot can go.

@masks = internal constant [4 x i32] [i32 0, i32 1, i32 3, i32 2147483647], align 4
@nested = internal constant [2 x [2 x i32]] [[2 x i32] [i32 1, i32 2], [2 x i32] [i32 3, i32 4]], align 4
@zero = internal constant [4 x i32] zeroinitializer, align 4
@signed = internal constant [2 x i32] [i32 1, i32 -1], align 4
@writable = internal global [2 x i32] [i32 1, i32 2], align 4
@bytes = internal constant [8 x i8] c"\01\02\03\04\05\06\07\08", align 4
@low = internal constant [3 x i32] [i32 0, i32 -2147483648, i32 0], align 2
@external = external constant [2 x i32], align 4

; CHECK-LABEL: from_mask:
; CHECK:       ldl [[M:\$[0-9]+]], 0(
; CHECK-NEXT:  and $16, [[M]], $0
define i64 @from_mask(i64 %v, i64 %n) {
  %p = getelementptr inbounds [4 x i32], ptr @masks, i64 0, i64 %n
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}

; CHECK-LABEL: from_nested:
; CHECK:       ldl [[M:\$[0-9]+]], 0(
; CHECK-NEXT:  and $16, [[M]], $0
define i64 @from_nested(i64 %v, i64 %n) {
  %p = getelementptr inbounds [2 x [2 x i32]], ptr @nested, i64 0, i64 %n, i64 1
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}

; CHECK-LABEL: from_zero:
; CHECK:       ldl [[M:\$[0-9]+]], 0(
; CHECK-NEXT:  and $16, [[M]], $0
define i64 @from_zero(i64 %v, i64 %n) {
  %p = getelementptr inbounds [4 x i32], ptr @zero, i64 0, i64 %n
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}

; A negative entry, a table that can be written, one of another element type
; and one whose initializer is somewhere else all keep the zapnot.
; CHECK-LABEL: from_signed:
; CHECK:       zapnot {{\$[0-9]+}}, 15
define i64 @from_signed(i64 %v, i64 %n) {
  %p = getelementptr inbounds [2 x i32], ptr @signed, i64 0, i64 %n
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}

; CHECK-LABEL: from_writable:
; CHECK:       zapnot {{\$[0-9]+}}, 15
define i64 @from_writable(i64 %v, i64 %n) {
  %p = getelementptr inbounds [2 x i32], ptr @writable, i64 0, i64 %n
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}

; CHECK-LABEL: from_bytes:
; CHECK:       zapnot {{\$[0-9]+}}, 15
define i64 @from_bytes(i64 %v, i64 %n) {
  %p = getelementptr inbounds [2 x i32], ptr @bytes, i64 0, i64 %n
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}

; CHECK-LABEL: from_external:
; CHECK:       zapnot {{\$[0-9]+}}, 15
define i64 @from_external(i64 %v, i64 %n) {
  %p = getelementptr inbounds [2 x i32], ptr @external, i64 0, i64 %n
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}

; With the table only two-byte aligned, a longword-aligned load can straddle
; two of its elements and pick up the sign bit of one.
; CHECK-LABEL: from_low:
; CHECK:       zapnot {{\$[0-9]+}}, 15
define i64 @from_low(i64 %v, i64 %n) {
  %p = getelementptr inbounds [2 x i32], ptr @low, i64 0, i64 %n
  %m = load i32, ptr %p, align 4
  %z = zext i32 %m to i64
  %r = and i64 %v, %z
  ret i64 %r
}
