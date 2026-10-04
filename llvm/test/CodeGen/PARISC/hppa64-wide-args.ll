; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; The 64-bit ABI starts an argument wider than a doubleword on an even slot
; (gcc's pa_function_arg), and an i128 keeps its high doubleword in the
; lower-numbered register.  clang passes aggregates as [N x i64].

; An i128 in slots 0-1: high in %r26, low in %r25.
; CHECK-LABEL: shl1:
; CHECK: shrpd %r26, %r25, 63, %r28
; CHECK: depd,z %r25, 62, 63, %r29
define i128 @shl1(i128 %a) {
  %r = shl i128 %a, 1
  ret i128 %r
}

; Slot 1 is skipped: the i128 is in slots 2-3.
; CHECK-LABEL: i128_slot2:
; CHECK-DAG: copy %r24, %r28
; CHECK-DAG: copy %r23, %r29
define i128 @i128_slot2(i64 %x, i128 %a) {
  ret i128 %a
}

; So is an aggregate, and the doubleword after it follows in slot 4.
; CHECK-LABEL: agg_slot2:
; CHECK: add,l %r23, %r22, %r28
define i64 @agg_slot2(i64 %x, [2 x i64] %a, i64 %y) {
  %b = extractvalue [2 x i64] %a, 1
  %r = add i64 %b, %y
  ret i64 %r
}

; A one-element array is a doubleword and is not aligned.
; CHECK-LABEL: agg_one:
; CHECK: copy %r25, %r28
define i64 @agg_one(i64 %x, [1 x i64] %a) {
  %b = extractvalue [1 x i64] %a, 0
  ret i64 %b
}

; An aggregate at slot 7 goes to slots 8-9 on the stack, the next argument
; to slot 10.
; CHECK-LABEL: agg_slot7:
; CHECK-DAG: ldd 16(%r29), {{%r[0-9]+}}
; CHECK-DAG: ldd 8(%r29), {{%r[0-9]+}}
define i64 @agg_slot7(i64 %a0, i64 %a1, i64 %a2, i64 %a3, i64 %a4, i64 %a5,
                      i64 %a6, [2 x i64] %s, i64 %y) {
  %b = extractvalue [2 x i64] %s, 1
  %r = add i64 %b, %y
  ret i64 %r
}

; Past the registers, slot 9 is skipped for slots 10-11.
; CHECK-LABEL: agg_slot9:
; CHECK-DAG: ldd 32(%r29), {{%r[0-9]+}}
; CHECK-DAG: ldd 16(%r29), {{%r[0-9]+}}
define i64 @agg_slot9(i64 %a0, i64 %a1, i64 %a2, i64 %a3, i64 %a4, i64 %a5,
                      i64 %a6, i64 %a7, i64 %a8, [2 x i64] %s, i64 %y) {
  %b = extractvalue [2 x i64] %s, 0
  %r = add i64 %b, %y
  ret i64 %r
}

; A 24-byte aggregate at slot 6 runs from %r20/%r19 onto the stack.
; CHECK-LABEL: agg_straddle:
; CHECK-DAG: ldd 8(%r29), {{%r[0-9]+}}
; CHECK-DAG: ldd 0(%r29), {{%r[0-9]+}}
define i64 @agg_straddle(i64 %a0, i64 %a1, i64 %a2, i64 %a3, i64 %a4, i64 %a5,
                         [3 x i64] %s, i64 %y) {
  %b = extractvalue [3 x i64] %s, 2
  %r = add i64 %b, %y
  ret i64 %r
}

; The caller side, and the skipped slot's FP register stays free: the double
; after the 24-byte aggregate is in slot 7 of the stack.
declare i64 @ext(i64, [2 x i64], i64, [3 x i64], double)
; CHECK-LABEL: call:
; CHECK-DAG: copy {{%r[0-9]+}}, %r24
; CHECK-DAG: copy {{%r[0-9]+}}, %r23
; CHECK-DAG: ldo 1(%r0), %r26
; CHECK-DAG: ldo 2(%r0), [[TWO:%r[0-9]+]]
; CHECK-DAG: copy [[TWO]], %r22
; CHECK-DAG: copy {{%r[0-9]+}}, %r20
; CHECK-DAG: copy {{%r[0-9]+}}, %r19
; CHECK-DAG: std {{%r[0-9]+}}, -64(%r30)
; CHECK-DAG: std {{%r[0-9]+}}, -56(%r30)
; CHECK-DAG: b,l ext, %r2
define i64 @call([2 x i64] %s, [3 x i64] %l) {
  %r = call i64 @ext(i64 1, [2 x i64] %s, i64 2, [3 x i64] %l, double 3.0)
  ret i64 %r
}

; A float is the one argument not promoted to fill its doubleword, and gcc
; puts it in the low-order end of the slot: the ninth argument's slot is at
; the argument pointer, so the float is at 4(%r29), and the eleventh's at 20.
; CHECK-LABEL: float_stack:
; CHECK-DAG: fldws 4(%r29), %fr{{[0-9]+}}L
; CHECK-DAG: fldw 20(%r29), %fr{{[0-9]+}}L
define float @float_stack(float %a0, float %a1, float %a2, float %a3,
                          float %a4, float %a5, float %a6, float %a7,
                          float %a8, i32 %a9, float %a10) {
  %r = fadd float %a8, %a10
  ret float %r
}

; The caller stores it there: the argument pointer is -80(%r30), so the slots
; are at -80 and -64 and the floats at -76 and -60.
; CHECK-LABEL: float_stack_call:
; CHECK-DAG: fstw %fr{{[0-9]+}}L, -76(%r30)
; CHECK-DAG: fstw %fr{{[0-9]+}}L, -60(%r30)
; CHECK-DAG: ldo -80(%r30), %r29
; CHECK-DAG: b,l float_stack, %r2
define float @float_stack_call(float %x, float %y) {
  %r = call float @float_stack(float %x, float %x, float %x, float %x,
                               float %x, float %x, float %x, float %x,
                               float %y, i32 5, float %y)
  ret float %r
}
