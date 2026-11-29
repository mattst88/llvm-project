; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; The generic opcodes whose instruction takes its shape from the value rather
; than from its operands, so the match table cannot express them: constants,
; comparisons and the control flow built on them, extends, constant shifts and
; frame and global addresses.  Each one is selected by hand.
;
; Wide, an i32 lives in a 64-bit register, so a comparison extends its operands
; by the predicate's signedness and compares all 64 bits with cmpb,*.

define i32 @const_small() {
; A constant that fits the fourteen bits an ldo reaches comes from %r0.
; CHECK-LABEL: const_small:
; CHECK: ldo 100(%r0), %r28
  ret i32 100
}

define i32 @const_large() {
; A wider one is split at bit 11 between ldil and ldo.
; CHECK-LABEL: const_large:
; CHECK: ldil 6, %r{{[0-9]+}}
; CHECK: ldo 57(%r{{[0-9]+}}), %r28
  ret i32 12345
}

define i32 @cmp_slt(i32 %a, i32 %b) {
; There is no set-on-condition; the answer is chosen by a compare and branch.
; CHECK-LABEL: cmp_slt:
; CHECK: comb,<
; WIDE-LABEL: cmp_slt:
; Wide, an i32 comparison compares the low words, without extending them.
; WIDE-NOT: extrd
; WIDE: comb,<{{(,n)?}} %r26, %r25,
  %c = icmp slt i32 %a, %b
  %r = zext i1 %c to i32
  ret i32 %r
}

define i32 @sel(i32 %c, i32 %a, i32 %b) {
; CHECK-LABEL: sel:
; CHECK: comb,<>
; WIDE-LABEL: sel:
; WIDE-NOT: extrd
; WIDE: comb,<>{{(,n)?}} %r26, %r0,
  %t = icmp ne i32 %c, 0
  %r = select i1 %t, i32 %a, i32 %b
  ret i32 %r
}

define i32 @branch(i32 %c) {
; CHECK-LABEL: branch:
; CHECK: comb,{{=|<>}}{{(,n)?}} %r26, %r0,
; WIDE-LABEL: branch:
; WIDE-NOT: extrd
; WIDE: comb,{{=|<>}}{{(,n)?}} %r26, %r0,
  %t = icmp ne i32 %c, 0
  br i1 %t, label %yes, label %no
yes:
  ret i32 1
no:
  ret i32 2
}

define i32 @merge(i32 %c, i32 %a) {
; A phi is copy-like: every operand shares one register-bank mapping.
; CHECK-LABEL: merge:
  %t = icmp ne i32 %c, 0
  br i1 %t, label %x, label %y
x:
  br label %j
y:
  br label %j
j:
  %r = phi i32 [ %a, %x ], [ 7, %y ]
  ret i32 %r
}

define i32 @sext16(i16 %a) {
; An extract names where the field ends and how long it is, counting from the
; left, so the low sixteen bits are (31, 16).
; CHECK-LABEL: sext16:
; CHECK: extrs %r26, 31, 16, %r28
; WIDE-LABEL: sext16:
; WIDE: extrd,s %r26, 63, 16, %r28
  %r = sext i16 %a to i32
  ret i32 %r
}

define i32 @shl_const(i32 %a) {
; A left shift by a constant is a deposit at a lower position.
; CHECK-LABEL: shl_const:
; CHECK: zdep %r26, 27, 28, %r28
  %r = shl i32 %a, 4
  ret i32 %r
}

define i32 @lshr_const(i32 %a) {
; CHECK-LABEL: lshr_const:
; CHECK: extru %r26, 27, 28, %r28
; WIDE-LABEL: lshr_const:
; WIDE: extrd,u %r26, 63, 32, %r[[V:[0-9]+]]
; WIDE: extrd,u %r[[V]], 59, 60, %r28
  %r = lshr i32 %a, 4
  ret i32 %r
}

define i32 @ashr_const(i32 %a) {
; CHECK-LABEL: ashr_const:
; CHECK: extrs %r26, 27, 28, %r28
; WIDE-LABEL: ashr_const:
; WIDE: extrd,s %r26, 63, 32, %r[[V:[0-9]+]]
; WIDE: extrd,s %r[[V]], 59, 60, %r28
  %r = ashr i32 %a, 4
  ret i32 %r
}

define i32 @shl_var(i32 %a, i32 %b) {
; A shift by a register goes through the shift-amount register.  The left
; shift is a deposit counted from the other end, so the amount is complemented
; first.
; CHECK-LABEL: shl_var:
; CHECK: subi 31, %r25, %r[[T:[0-9]+]]
; CHECK: mtsar %r[[T]]
; CHECK: zvdep %r26, 32, %r28
  %r = shl i32 %a, %b
  ret i32 %r
}

define i32 @lshr_var(i32 %a, i32 %b) {
; CHECK-LABEL: lshr_var:
; CHECK: mtsar %r25
; CHECK: vshd %r0, %r26, %r28
  %r = lshr i32 %a, %b
  ret i32 %r
}

define i32 @ashr_var(i32 %a, i32 %b) {
; The signed extract ends at SAR, which counts from the left, so the amount is
; complemented as for the left shift: mtsarcm in the wide form.
; CHECK-LABEL: ashr_var:
; CHECK: subi 31, %r25, %r[[T:[0-9]+]]
; CHECK: mtsar %r[[T]]
; CHECK: vextrs %r26, 32, %r28
; WIDE-LABEL: ashr_var:
; WIDE: mtsarcm %r{{[0-9]+}}
; WIDE: extrd,s %r{{[0-9]+}}, %sar, 64, %r28
  %r = ashr i32 %a, %b
  ret i32 %r
}

@g = external global i32

define ptr @global_addr() {
; CHECK-LABEL: global_addr:
; CHECK: addil LT'g, %r27
; CHECK: ldw RT'g(%r1), %r28
  ret ptr @g
}

define i32 @stack_slot() {
; A frame index becomes an ldo whose offset the frame layout fills in.
; CHECK-LABEL: stack_slot:
; CHECK: ldo {{-?[0-9]+}}(%r30), %r{{[0-9]+}}
  %p = alloca i32
  store i32 3, ptr %p
  %r = load i32, ptr %p
  ret i32 %r
}
