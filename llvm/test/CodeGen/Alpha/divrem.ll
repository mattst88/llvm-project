; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-objdump -dr - | FileCheck --check-prefix=OBJ %s

; Alpha has no integer division instruction; division and remainder call the
; millicode routines with the operands in $24/$25, entered through $23, result
; in $27.  The call loads the routine's address itself and is marked as the
; load's use, as a direct call is, so that a linker that can reach the routine
; with a branch turns the pair into a bsr.  There is no hint, which would stop
; it, and no ldgp after, since the routine preserves $29.

; OBJ-LABEL: <sdiv>:
; OBJ:         ldq $27, 0($29)
; OBJ-NEXT:    R_ALPHA_LITERAL __divq
; OBJ-NEXT:    jsr $23, ($27)
; OBJ-NEXT:    R_ALPHA_LITUSE *ABS*+0x3
; OBJ-NEXT:    bis $31, $27, $0

; CHECK-LABEL: sdiv:
; CHECK-DAG:   ldq $27, __divq($29){{.*}}!literal![[N:[0-9]+]]
; CHECK-DAG:   bis $31, $16, $24
; CHECK-DAG:   bis $31, $17, $25
; CHECK:       jsr $23, ($27){{[[:space:]]+}}!lituse_jsr![[N]]{{$}}
; CHECK:       bis $31, $27, $0
; CHECK:       ret
define i64 @sdiv(i64 %a, i64 %b) {
  %r = sdiv i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: udiv:
; CHECK-DAG:   ldq $27, __divqu($29){{.*}}!literal![[N:[0-9]+]]
; CHECK-DAG:   bis $31, $16, $24
; CHECK-DAG:   bis $31, $17, $25
; CHECK:       jsr $23, ($27){{[[:space:]]+}}!lituse_jsr![[N]]{{$}}
; CHECK:       bis $31, $27, $0
; CHECK:       ret
define i64 @udiv(i64 %a, i64 %b) {
  %r = udiv i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: srem:
; CHECK-DAG:   ldq $27, __remq($29){{.*}}!literal![[N:[0-9]+]]
; CHECK-DAG:   bis $31, $16, $24
; CHECK-DAG:   bis $31, $17, $25
; CHECK:       jsr $23, ($27){{[[:space:]]+}}!lituse_jsr![[N]]{{$}}
; CHECK:       bis $31, $27, $0
; CHECK:       ret
define i64 @srem(i64 %a, i64 %b) {
  %r = srem i64 %a, %b
  ret i64 %r
}

; CHECK-LABEL: urem:
; CHECK-DAG:   ldq $27, __remqu($29){{.*}}!literal![[N:[0-9]+]]
; CHECK-DAG:   bis $31, $16, $24
; CHECK-DAG:   bis $31, $17, $25
; CHECK:       jsr $23, ($27){{[[:space:]]+}}!lituse_jsr![[N]]{{$}}
; CHECK:       bis $31, $27, $0
; CHECK:       ret
define i64 @urem(i64 %a, i64 %b) {
  %r = urem i64 %a, %b
  ret i64 %r
}

; A 32-bit division calls the longword routines, which extend their own
; operands and return the result sign-extended, as every 32-bit value is held.
; They still test the whole divisor register for zero before extending it, so
; the operands are passed sign-extended; the result needs no extension.
; CHECK-LABEL: sdiv32:
; CHECK-DAG:   addl $16, $31, $24
; CHECK-DAG:   addl $17, $31, $25
; CHECK:       ldq $27, __divl($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK-NEXT:  bis $31, $27, $0
; CHECK-NEXT:  ret
define signext i32 @sdiv32(i32 %a, i32 %b) {
  %r = sdiv i32 %a, %b
  ret i32 %r
}

; The unsigned routine zero-extends the operands itself; its result is still
; sign-extended, so a zeroext return clears the high half.
; CHECK-LABEL: udiv32:
; CHECK-DAG:   addl $16, $31, $24
; CHECK-DAG:   addl $17, $31, $25
; CHECK:       ldq $27, __divlu($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK-NEXT:  zapnot $27, 15, $0
; CHECK-NEXT:  ret
define zeroext i32 @udiv32(i32 %a, i32 %b) {
  %r = udiv i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: srem32:
; CHECK-DAG:   addl $16, $31, $24
; CHECK-DAG:   addl $17, $31, $25
; CHECK:       ldq $27, __reml($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK-NEXT:  bis $31, $27, $0
; CHECK-NEXT:  ret
define signext i32 @srem32(i32 %a, i32 %b) {
  %r = srem i32 %a, %b
  ret i32 %r
}

; CHECK-LABEL: urem32:
; CHECK-DAG:   addl $16, $31, $24
; CHECK-DAG:   addl $17, $31, $25
; CHECK:       ldq $27, __remlu($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK-NEXT:  zapnot $27, 15, $0
; CHECK-NEXT:  ret
define zeroext i32 @urem32(i32 %a, i32 %b) {
  %r = urem i32 %a, %b
  ret i32 %r
}

; Operands that are already sign-extended are passed as they are, and a
; quotient used as a 32-bit value is not extended again.
; CHECK-LABEL: sdiv32_ext:
; CHECK-NOT:   addl
; CHECK-DAG:   bis $31, $16, $24
; CHECK-DAG:   bis $31, $17, $25
; CHECK-DAG:   ldq $27, __divl($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK-NEXT:  addl $27, 1, $0
; CHECK-NEXT:  ret
define signext i32 @sdiv32_ext(i32 signext %a, i32 signext %b) {
  %q = sdiv i32 %a, %b
  %r = add i32 %q, 1
  ret i32 %r
}

; A constant divisor is still a multiply.
; CHECK-LABEL: udiv32_const:
; CHECK-NOT:   jsr
; CHECK:       ret
define zeroext i32 @udiv32_const(i32 zeroext %a) {
  %r = udiv i32 %a, 7
  ret i32 %r
}

; Two of them in one function.  The millicode preserves $29, so the second
; literal load reads the global pointer the prologue established and no ldgp
; reload appears between the calls -- which is also why the B4 invariant
; (AlphaVerifyInvariants) must not treat a DIVCALL as clobbering it.  A plain
; call between two literal loads would be reloaded; this one is not.
; CHECK-LABEL: two_divs:
; CHECK:       ldgp $29, 0($27)
; CHECK:       ldq $27, __divq($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
; CHECK-NOT:   ldgp
; CHECK:       ldq $27, __divqu($29){{.*}}!literal
; CHECK:       jsr $23, ($27)
define i64 @two_divs(i64 %a, i64 %b) {
  %s = sdiv i64 %a, %b
  %u = udiv i64 %a, %b
  %r = add i64 %s, %u
  ret i64 %r
}
