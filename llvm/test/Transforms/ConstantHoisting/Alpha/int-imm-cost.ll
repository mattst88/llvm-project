; RUN: opt -mtriple=alpha-unknown-linux-gnu -passes=consthoist -S < %s | FileCheck %s

; AlphaTTIImpl::getIntImmCost prices a constant by the instructions that build
; it: one lda for a signed 16-bit value, an ldah/lda pair for a 32-bit one, and
; four for anything wider.  ConstantHoisting reads that price, so a wide
; constant used three times is materialized once and reused, while a 16-bit one
; stays where it is -- rematerializing it is as cheap as keeping it live.

; CHECK-LABEL: @narrow(
; CHECK-NOT: %const
define i64 @narrow(i64 %a, i64 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = add i64 %a, 1234
  br label %z

y:
  %r2 = add i64 %b, 1234
  br label %z

z:
  %p = phi i64 [ %r1, %x ], [ %r2, %y ]
  %q = add i64 %p, 1234
  ret i64 %q
}

; CHECK-LABEL: @wide(
; CHECK: %const = bitcast i64 4822678189205111 to i64
; CHECK: add i64 %a, %const
; CHECK: add i64 %b, %const
; CHECK: add i64 %p, %const
define i64 @wide(i64 %a, i64 %b, i1 %c) {
entry:
  br i1 %c, label %x, label %y

x:
  %r1 = add i64 %a, 4822678189205111
  br label %z

y:
  %r2 = add i64 %b, 4822678189205111
  br label %z

z:
  %p = phi i64 [ %r1, %x ], [ %r2, %y ]
  %q = add i64 %p, 4822678189205111
  ret i64 %q
}

; Two wide constants are each materialized once.  Neither is rebuilt from the
; other by adding their difference: an add takes a 16-bit immediate, and this
; difference would itself be a wide constant.  bigfib divided by 1000000000 and
; multiplied by it again in a loop, and the multiplier was loaded from the
; constant pool as 0xf00000003b9aca01 and added to 0x0fffffffffffffff.
; CHECK-LABEL: @far_apart(
; CHECK-DAG:     %[[BIG:.*]] = bitcast i64 1152921504606846975 to i64
; CHECK-DAG:     %[[BILLION:.*]] = bitcast i64 1000000000 to i64
; CHECK-NOT:     %const_mat
; CHECK:         mul i64 %x, %[[BILLION]]
; CHECK:         mul i64 %y, %[[BILLION]]
; CHECK:         mul i64 %n, %[[BIG]]
; CHECK:         mul i64 %x, %[[BIG]]
define void @far_apart(i64 %n, i64 %x, i64 %y, ptr %p) {
  %m = mul i64 %x, 1000000000
  store volatile i64 %m, ptr %p
  %m1 = mul i64 %y, 1000000000
  store volatile i64 %m1, ptr %p
  %m2 = mul i64 %n, 1152921504606846975
  store volatile i64 %m2, ptr %p
  %m3 = mul i64 %x, 1152921504606846975
  store volatile i64 %m3, ptr %p
  ret void
}

; A mask of whole bytes is a zapnot's immediate, so there is nothing to hoist.
define i64 @byte_mask(i1 %c, i64 %x, i64 %y) {
; CHECK-LABEL: @byte_mask(
; CHECK-NOT:     bitcast
; CHECK:         and i64 %x, 4294967295
; CHECK:         and i64 %y, 4294967295
; CHECK:         and i64 %r, 281474976645120
; CHECK:         and i64 %s, 281474976645120
entry:
  %a = and i64 %x, 4294967295
  br i1 %c, label %t, label %e
t:
  %b = and i64 %y, 4294967295
  %r = mul i64 %a, %b
  %m = and i64 %r, 281474976645120
  ret i64 %m
e:
  %s = mul i64 %a, 3
  %n = and i64 %s, 281474976645120
  ret i64 %n
}
