; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O0 < %s | FileCheck %s --check-prefix=O0
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=OBJ

; A counted loop closes with addib, as gcc's decrement_and_branch_until_zero:
; the step of the counter and its test against zero are one instruction.

; CHECK-LABEL: sum:
; CHECK:       .LBB0_1:
; CHECK-NOT:     ldo -1
; CHECK:         addib,<> -1, %r25, .LBB0_1
; O0-LABEL:    sum:
; O0-NOT:        addib
; O0:          .Lfunc_end0:
define i32 @sum(ptr %p, i32 %n) {
entry:
  %z = icmp eq i32 %n, 0
  br i1 %z, label %exit, label %loop
loop:
  %i = phi i32 [ %n, %entry ], [ %d, %loop ]
  %q = phi ptr [ %p, %entry ], [ %q1, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s1, %loop ]
  %v = load i32, ptr %q
  %s1 = add i32 %s, %v
  %q1 = getelementptr i32, ptr %q, i32 1
  %d = add i32 %i, -1
  %c = icmp ne i32 %d, 0
  br i1 %c, label %loop, label %exit
exit:
  %r = phi i32 [ 0, %entry ], [ %s1, %loop ]
  ret i32 %r
}

; A doubleword counter takes addib's doubleword condition.
; CHECK-LABEL: count64:
; NARROW:        ldo -1(
; WIDE:        .LBB1_[[L:[0-9]+]]:
; WIDE-NOT:      ldo -1
; WIDE:          addib,*<>{{(,n)?}} -1, %r25, .LBB1_[[L]]
; OBJ-LABEL:   <count64>:
; OBJ:           af 3f bf f7 addib,*<>,n -1, %r25,
define void @count64(ptr %p, i64 %n) {
entry:
  br label %loop
loop:
  %i = phi i64 [ %n, %entry ], [ %d, %loop ]
  store volatile i64 %i, ptr %p
  %d = add i64 %i, -1
  %c = icmp ne i64 %d, 0
  br i1 %c, label %loop, label %exit
exit:
  ret void
}

; The step is five bits: -16 is addib's, 16 is not.
; CHECK-LABEL: step16:
; CHECK:         addib,<>,n -16, %r25,
; CHECK-LABEL: step17:
; CHECK:         ldo -17(%r25), %r25
; CHECK-NOT:     addib
; CHECK:       .Lfunc_end3:
; OBJ-LABEL:   <step16>:
; OBJ:           af 21 3f f7 addib,<>,n -16, %r25,
define void @step16(ptr %p, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ %n, %entry ], [ %d, %loop ]
  store volatile i32 %i, ptr %p
  %d = add i32 %i, -16
  %c = icmp ne i32 %d, 0
  br i1 %c, label %loop, label %exit
exit:
  ret void
}

define void @step17(ptr %p, i32 %n) {
entry:
  br label %loop
loop:
  %i = phi i32 [ %n, %entry ], [ %d, %loop ]
  store volatile i32 %i, ptr %p
  %d = add i32 %i, -17
  %c = icmp ne i32 %d, 0
  br i1 %c, label %loop, label %exit
exit:
  ret void
}

; A branch forward is an addib too, and takes the nullified slot the
; fall-through fills.
; CHECK-LABEL: add_zero:
; CHECK:         ldw 0(%r26), [[V:%r[0-9]+]]
; CHECK-NEXT:    addib,=,n 3, [[V]], .LBB4_
; CHECK-NEXT:    stw [[V]], 0(%r26)
; OBJ-LABEL:   <add_zero>:
; OBJ:           a6 66 20 0a addib,=,n 3, %r19,
define void @add_zero(ptr %p, ptr %q) {
entry:
  %v = load i32, ptr %p
  %v1 = add i32 %v, 3
  %z = icmp eq i32 %v1, 0
  br i1 %z, label %wrap, label %done
wrap:
  store volatile i32 0, ptr %q
  br label %done
done:
  store i32 %v1, ptr %p
  ret void
}
