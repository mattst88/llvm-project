; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -verify-machineinstrs < %s | FileCheck %s

; Alpha has no integer division instruction.  The routines that stand in for
; one are not ordinary functions -- __divq and friends take the dividend in
; $24 and the divisor in $25, are entered through $23 with their address in
; $27, and return in $27 -- so the generic libcall machinery cannot be pointed
; at them and AlphaInstructionSelector::selectDivRem builds the sequence.
;
; A type narrower than a quadword is widened first, sign-extended for the
; signed operations and zero-extended for the unsigned ones, because the
; millicode divides the whole register.

; CHECK-LABEL: sdiv64:
; CHECK:       bis $31, $16, $24
; CHECK:       bis $31, $17, $25
; CHECK:       ldq $27, __divq($29){{.*}}!literal
; CHECK:       jsr $23, ($27){{[[:space:]]+}}!lituse_jsr!
; CHECK:       bis $31, $27, $0
define i64 @sdiv64(i64 %a, i64 %b) {
  %r = sdiv i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: udiv64:
; CHECK:       ldq $27, __divqu($29){{.*}}!literal
define i64 @udiv64(i64 %a, i64 %b) {
  %r = udiv i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: srem64:
; CHECK:       ldq $27, __remq($29){{.*}}!literal
define i64 @srem64(i64 %a, i64 %b) {
  %r = srem i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: urem64:
; CHECK:       ldq $27, __remqu($29){{.*}}!literal
define i64 @urem64(i64 %a, i64 %b) {
  %r = urem i64 %a, %b
  ret i64 %r
}

; A signed longword is sign-extended into the register with addl.
; CHECK-LABEL: sdiv32:
; CHECK:       addl $16, $31, $24
; CHECK:       addl $17, $31, $25
; CHECK:       ldq $27, __divq($29){{.*}}!literal
define i32 @sdiv32(i32 %a, i32 %b) {
  %r = sdiv i32 %a, %b
  ret i32 %r
}

; An unsigned one is zero-extended with zapnot.
; CHECK-LABEL: urem32:
; CHECK:       zapnot $16, 15, $24
; CHECK:       zapnot $17, 15, $25
; CHECK:       ldq $27, __remqu($29){{.*}}!literal
define i32 @urem32(i32 %a, i32 %b) {
  %r = urem i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: urem16:
; CHECK:       zapnot $16, 3, $24
; CHECK:       zapnot $17, 3, $25
; CHECK:       ldq $27, __remqu($29){{.*}}!literal
define i16 @urem16(i16 %a, i16 %b) {
  %r = urem i16 %a, %b
  ret i16 %r
}

; CHECK-LABEL: udiv8:
; CHECK:       and $16, 255, $24
; CHECK:       and $17, 255, $25
; CHECK:       ldq $27, __divqu($29){{.*}}!literal
define i8 @udiv8(i8 %a, i8 %b) {
  %r = udiv i8 %a, %b
  ret i8 %r
}

; The millicode preserves everything but $23/$24/$25/$27/$28, so a value in an
; argument register stays live across the call and no ldgp follows it.
; CHECK-LABEL: two_divisions:
; CHECK:       ldq $27, __divq($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK-NOT:   ldgp
; CHECK:       bis $31, $18, $25
; CHECK:       ldq $27, __divq($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK:       mulq
define i64 @two_divisions(i64 %a, i64 %b, i64 %c) {
  %x = sdiv i64 %a, %b
  %y = sdiv i64 %x, %c
  %z = mul i64 %x, %y
  ret i64 %z
}

; The millicode takes the dividend in $24 and hands the result back in $27, so
; both ends of the sequence are copies with a physical register on one side --
; which names no class for the virtual register on the other.  When a division
; feeds a division nothing else names one either, and the value reaches the
; register allocator with no class at all.
; CHECK-LABEL: chained:
; CHECK:      ldq $27, __divqu($29){{.*}}!literal
; CHECK:      ldq $27, __remqu($29){{.*}}!literal
define i64 @chained(i64 %a, i64 %b, i64 %c) {
  %q = udiv i64 %a, %b
  %r = urem i64 %q, %c
  ret i64 %r
}
