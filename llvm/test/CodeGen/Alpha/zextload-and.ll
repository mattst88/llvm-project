; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s

; A zero-extended longword load is ldl and zapnot 15.  When the loaded value
; is only masked to within its low 32 bits, the zapnot is dead.

; CHECK-LABEL: mask:
; CHECK:       ldl $[[V:[0-9]+]], 0($16)
; CHECK-NEXT:  and $[[V]], 15, $0
; CHECK-NEXT:  ret
define i64 @mask(ptr %p) {
  %v = load i32, ptr %p
  %z = zext i32 %v to i64
  %a = and i64 %z, 15
  ret i64 %a
}

; Every user masks it.
; CHECK-LABEL: two_masks:
; CHECK:       ldl
; CHECK-NOT:   zapnot
; CHECK:       ret
define i64 @two_masks(ptr %p) {
  %v = load i32, ptr %p
  %z = zext i32 %v to i64
  %a = and i64 %z, 15
  %b = and i64 %z, 4080
  %r = mul i64 %a, %b
  ret i64 %r
}

; One user needs the whole zero-extended value.
; CHECK-LABEL: other_user:
; CHECK:       ldl $[[V:[0-9]+]], 0($16)
; CHECK:       zapnot $[[V]], 15,
; CHECK:       ret
define i64 @other_user(ptr %p) {
  %v = load i32, ptr %p
  %z = zext i32 %v to i64
  %a = and i64 %z, 15
  %r = add i64 %a, %z
  ret i64 %r
}

; A misaligned load is still assembled from its two quadwords.
; CHECK-LABEL: unaligned:
; CHECK:       ldq_u
; CHECK:       ldq_u
; CHECK:       ret
define i64 @unaligned(ptr %p) {
  %v = load i32, ptr %p, align 1
  %z = zext i32 %v to i64
  %a = and i64 %z, 15
  ret i64 %a
}
