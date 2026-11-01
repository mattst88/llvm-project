; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 < %s | FileCheck %s

; ldb zero-extends, so the mask after the join does nothing.
; CHECK-LABEL: phi_of_bytes:
; CHECK-NOT: extru
; CHECK: add,l
define i32 @phi_of_bytes(ptr %p, i32 %n, i1 %c) {
entry:
  %a = load i8, ptr %p
  br i1 %c, label %then, label %join
then:
  %q = getelementptr i8, ptr %p, i32 1
  %b = load i8, ptr %q
  br label %join
join:
  %v = phi i8 [ %a, %entry ], [ %b, %then ]
  %z = zext i8 %v to i32
  %r = add i32 %z, %n
  ret i32 %r
}

; A halfword does not fit in eight bits, so this mask stays. The loads are
; volatile so that selection cannot narrow them to bytes.
; CHECK-LABEL: half_masked_to_byte:
; CHECK: extru {{.*}}, 31, 8,
define i32 @half_masked_to_byte(ptr %p, i32 %n, i1 %c) {
entry:
  %a = load volatile i16, ptr %p
  br i1 %c, label %then, label %join
then:
  %q = getelementptr i16, ptr %p, i32 1
  %b = load volatile i16, ptr %q
  br label %join
join:
  %v = phi i16 [ %a, %entry ], [ %b, %then ]
  %z = and i16 %v, 255
  %w = zext i16 %z to i32
  %r = add i32 %w, %n
  ret i32 %r
}

; The value from the argument is unknown, so the mask stays.
; CHECK-LABEL: phi_of_unknown:
; CHECK: extru {{.*}}, 31, 8,
define i32 @phi_of_unknown(ptr %p, i8 %x, i32 %n, i1 %c) {
entry:
  br i1 %c, label %then, label %join
then:
  %b = load i8, ptr %p
  br label %join
join:
  %v = phi i8 [ %x, %entry ], [ %b, %then ]
  %z = zext i8 %v to i32
  %r = add i32 %z, %n
  ret i32 %r
}
