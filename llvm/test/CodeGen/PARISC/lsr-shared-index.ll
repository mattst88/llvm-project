; RUN: llc < %s -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 | FileCheck %s

; Three separate rows of FP accesses share an index instead of stepping
; three pointers.
define void @rows(ptr noalias %a, ptr noalias %b, ptr noalias %c, i32 %n) {
; CHECK-LABEL: rows:
; CHECK-NOT: ,ma
; CHECK: flddx,s
; CHECK-NOT: ,ma
; CHECK: fstdx,s
; CHECK-NOT: ,ma
; CHECK: bv
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %pa = getelementptr double, ptr %a, i32 %i
  %pb = getelementptr double, ptr %b, i32 %i
  %pc = getelementptr double, ptr %c, i32 %i
  %x = load double, ptr %pa
  %y = load double, ptr %pb
  %z = fadd double %x, %y
  store double %z, ptr %pc
  %i.next = add i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop
exit:
  ret void
}

; Two rows keep their post-incremented pointers.
define void @two_rows(ptr noalias %a, ptr noalias %b, i32 %n) {
; CHECK-LABEL: two_rows:
; CHECK: ,ma
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %pa = getelementptr double, ptr %a, i32 %i
  %pb = getelementptr double, ptr %b, i32 %i
  %x = load double, ptr %pa
  %z = fadd double %x, %x
  store double %z, ptr %pb
  %i.next = add i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop
exit:
  ret void
}
