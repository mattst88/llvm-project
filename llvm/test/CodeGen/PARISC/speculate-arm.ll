; RUN: llc -enable-shrink-wrap=false -parisc-enable-early-return=false -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -O2 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -enable-shrink-wrap=false -parisc-enable-early-return=false -mtriple=hppa64-unknown-linux-gnu -O2 < %s | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -enable-shrink-wrap=false -parisc-enable-early-return=false -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -O2 -global-isel -global-isel-abort=1 < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -enable-shrink-wrap=false -parisc-enable-early-return=false -mtriple=hppa64-unknown-linux-gnu -O2 -global-isel -global-isel-abort=1 < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; An arm of one instruction that jumps on is not branched around: when its
; result is dead where the branch goes, it runs on both paths, in the delay
; slot of one branch to the arm's destination, as gcc's.

declare i32 @g(i32)

; The early return's constant is set on both paths, by one branch to the
; return.  The constant goes in that branch's slot, so nothing is nullified.
; CHECK-LABEL: early:
; CHECK:       cmpib,< 5, %r26, [[RET:.LBB[0-9_]+]]
; CHECK-NEXT:  copy %r0, %r28
; CHECK-NOT:   b,n
; CHECK:       [[RET]]:
define i32 @early(i32 %a) nounwind {
entry:
  %c = icmp sgt i32 %a, 5
  br i1 %c, label %ret, label %body
body:
  %r = call i32 @g(i32 %a)
  %s = call i32 @g(i32 %r)
  %t = add i32 %s, %r
  br label %ret
ret:
  %v = phi i32 [ 0, %entry ], [ %t, %body ]
  ret i32 %v
}

; A store may not run on the path that skipped it.
; CHECK-LABEL: store:
; CHECK-NOT:   stw %r0
; CHECK:       cmpib,{{>|>=}},n
; CHECK-NEXT:  stw %r0, 0(%r25)
; CHECK:       b .LBB
define i32 @store(i32 %a, ptr %p) nounwind {
entry:
  %c = icmp sgt i32 %a, 5
  br i1 %c, label %arm, label %body
arm:
  store i32 0, ptr %p
  br label %ret
body:
  %r = call i32 @g(i32 %a)
  %s = call i32 @g(i32 %r)
  %t = add i32 %s, %r
  br label %ret
ret:
  %v = phi i32 [ %a, %arm ], [ %t, %body ]
  ret i32 %v
}

; The arm sets the register the branch compares, which the branch needs as it
; was.  The restore of the global pointer after the call fills the slot for
; both paths, and the constant stays in the arm.
; CHECK-LABEL: compared:
; CHECK-NOT:   ldo -2(%r0)
; NARROW:      comb,= %r28, %r0, [[BODY:.LBB[0-9_]+]]
; NARROW-NEXT: ldw -{{[0-9]+}}(%r{{[0-9]+}}), %r19
; NARROW:      ldo -2(%r0), %r28
; NARROW:      [[BODY]]:
; WIDE:        comb,= %r28, %r0, [[BODY:.LBB[0-9_]+]]
; WIDE-NEXT:   copy {{%r[0-9]+}}, %r27
; WIDE-NEXT:   ; %bb.1:
; WIDE:        ldo -2(%r0), %r{{19|28}}
; WIDE:        [[BODY]]:
define i32 @compared(i32 %a) nounwind {
entry:
  %x = call i32 @g(i32 %a)
  %c = icmp ne i32 %x, 0
  br i1 %c, label %ret, label %body
body:
  %r = call i32 @g(i32 %a)
  %s = call i32 @g(i32 %r)
  %u = call i32 @g(i32 %s)
  %w = call i32 @g(i32 %u)
  %y = add i32 %r, %s
  %z = add i32 %u, %w
  %q = add i32 %y, %z
  %q2 = add i32 %q, %a
  br label %ret
ret:
  %v = phi i32 [ -2, %entry ], [ %q2, %body ]
  ret i32 %v
}
