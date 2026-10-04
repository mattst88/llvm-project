; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; The combiner narrows a load whose value is masked to its low bits.  PA-RISC
; is big-endian, so those bits are at the end of the original access, as the
; SelectionDAG path has them.

; CHECK-LABEL: w_h:
; CHECK:       ldh 2(%r26), %r28
define i32 @w_h(ptr %p) {
  %l = load i32, ptr %p
  %a = and i32 %l, 65535
  ret i32 %a
}

; CHECK-LABEL: w_b:
; CHECK:       ldb 3(%r26), %r28
define i32 @w_b(ptr %p) {
  %l = load i32, ptr %p
  %a = and i32 %l, 255
  ret i32 %a
}

; The offset is into the memory access, not the register.
; CHECK-LABEL: h_b:
; CHECK:       ldb 1(%r26), %r28
define i32 @h_b(ptr %p) {
  %l = load i16, ptr %p
  %z = zext i16 %l to i32
  %a = and i32 %z, 255
  ret i32 %a
}

; A volatile access keeps its size.
; CHECK-LABEL: w_h_vol:
; CHECK:       ldw 0(%r26), [[R:%r[0-9]+]]
; NARROW:      extru [[R]], 31, 16, %r28
; WIDE:        extrd,u [[R]], 63, 16, %r28
define i32 @w_h_vol(ptr %p) {
  %l = load volatile i32, ptr %p
  %a = and i32 %l, 65535
  ret i32 %a
}

; CHECK-LABEL: d_w:
; NARROW:      ldw 4(%r26), %r29
; WIDE:        ldw 4(%r26), %r28
define i64 @d_w(ptr %p) {
  %l = load i64, ptr %p
  %a = and i64 %l, 4294967295
  ret i64 %a
}

; The multiply-high a division by a constant makes has its high half masked
; off from a word that went through memory.
; CHECK-LABEL: umulh_i8:
; CHECK:       xmpyu %fr4L, %fr5L, %fr4
; NARROW-NEXT: fstds %fr4, -16(%r30)
; NARROW-NEXT: ldh -10(%r30), {{%r[0-9]+}}
; WIDE-NEXT:   fstd %fr4, -64(%r30)
; WIDE-NEXT:   ldh -58(%r30), {{%r[0-9]+}}
define i8 @umulh_i8(i8 %a, i8 %b) {
  %x = zext i8 %a to i16
  %y = zext i8 %b to i16
  %m = mul i16 %x, %y
  %s = lshr i16 %m, 8
  %r = trunc i16 %s to i8
  ret i8 %r
}
