; RUN: opt -mtriple=hppa-unknown-linux-gnu -passes=consthoist -S < %s | FileCheck %s
; RUN: opt -mtriple=hppa64-unknown-linux-gnu -passes=consthoist -S < %s | FileCheck %s

; PARISCTTIImpl::getIntImmCost prices a constant by the instructions selection
; builds it with, and getIntImmCostInst makes an immediate free where selection
; folds it.  ConstantHoisting builds a constant used three times once when it
; costs more than one instruction, and leaves the rest where they are.

; An ldil and ldo pair is built once and shared.
; CHECK-LABEL: @word(
; CHECK: %const = bitcast i32 305419896 to i32
; CHECK: add i32 %a, %const
; CHECK: add i32 %b, %const
; CHECK: add i32 %p, %const
define i32 @word(i32 %a, i32 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = add i32 %a, 305419896
  br label %z

y:
  %r2 = add i32 %b, 305419896
  br label %z

z:
  %p = phi i32 [ %r1, %x ], [ %r2, %y ]
  %q = add i32 %p, 305419896
  ret i32 %q
}

; One ldo, folded into the add.
; CHECK-LABEL: @ldo(
; CHECK-NOT: %const
; CHECK: ret i32
define i32 @ldo(i32 %a, i32 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = add i32 %a, 8000
  br label %z

y:
  %r2 = add i32 %b, 8000
  br label %z

z:
  %p = phi i32 [ %r1, %x ], [ %r2, %y ]
  %q = add i32 %p, 8000
  ret i32 %q
}

; One zdepi builds 15 << 10.
; CHECK-LABEL: @zdepi(
; CHECK-NOT: %const
; CHECK: ret i32
define i32 @zdepi(i32 %a, i32 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = xor i32 %a, 15360
  br label %z

y:
  %r2 = xor i32 %b, 15360
  br label %z

z:
  %p = phi i32 [ %r1, %x ], [ %r2, %y ]
  %q = xor i32 %p, 15360
  ret i32 %q
}

; A depi 0 clears the field; no mask is built.
; CHECK-LABEL: @field(
; CHECK-NOT: %const
; CHECK: ret i32
define i32 @field(i32 %a, i32 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = and i32 %a, -1044481
  br label %z

y:
  %r2 = and i32 %b, -1044481
  br label %z

z:
  %p = phi i32 [ %r1, %x ], [ %r2, %y ]
  %q = and i32 %p, -1044481
  ret i32 %q
}

; A multiply by a constant is selected from the constant, as shifts and adds.
; CHECK-LABEL: @multiply(
; CHECK-NOT: %const
; CHECK: ret i32
define i32 @multiply(i32 %a, i32 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = mul i32 %a, 305419896
  br label %z

y:
  %r2 = mul i32 %b, 305419896
  br label %z

z:
  %p = phi i32 [ %r1, %x ], [ %r2, %y ]
  %q = mul i32 %p, 305419896
  ret i32 %q
}

; Four instructions for a register pair, six for a doubleword.
; CHECK-LABEL: @dword(
; CHECK: %const = bitcast i64 81985529216486895 to i64
; CHECK: xor i64 %a, %const
; CHECK: xor i64 %b, %const
; CHECK: xor i64 %p, %const
define i64 @dword(i64 %a, i64 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = xor i64 %a, 81985529216486895
  br label %z

y:
  %r2 = xor i64 %b, 81985529216486895
  br label %z

z:
  %p = phi i64 [ %r1, %x ], [ %r2, %y ]
  %q = xor i64 %p, 81985529216486895
  ret i64 %q
}

; An ldil into the high word of a pair, or one depdi,z.
; CHECK-LABEL: @dzdepi(
; CHECK-NOT: %const
; CHECK: ret i64
define i64 @dzdepi(i64 %a, i64 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = xor i64 %a, 1152921504606846976
  br label %z

y:
  %r2 = xor i64 %b, 1152921504606846976
  br label %z

z:
  %p = phi i64 [ %r1, %x ], [ %r2, %y ]
  %q = xor i64 %p, 1152921504606846976
  ret i64 %q
}
