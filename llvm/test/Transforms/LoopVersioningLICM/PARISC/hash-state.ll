; RUN: opt -passes='default<O2>' -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s --check-prefix=O2
; RUN: opt -passes='default<O1>' -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s --check-prefix=O1

; A hash's state is reached through a pointer that may alias its input.  At -O2
; the loop is versioned on that, and the unaliased copy keeps the state in a
; register: its store sinks out of the loop.  -O1 keeps the single loop.

; O2-LABEL: @update(
; O2: for.body.lver.check:
; O2: for.body:
; O2-NOT: store
; O2: exit.loopexit.loopexit{{[0-9]*}}:
; O2: store i32 %a.lcssa, ptr %state
; O1-LABEL: @update(
; O1-NOT: lver
; O1: ret void
define void @update(ptr %state, ptr %in, i32 %n) {
entry:
  %c = icmp sgt i32 %n, 0
  br i1 %c, label %for.body, label %exit

for.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %for.body ]
  %p = getelementptr inbounds i32, ptr %in, i32 %i
  %v = load i32, ptr %p
  %s = load i32, ptr %state
  %m = mul i32 %s, 31
  %a = add i32 %m, %v
  store i32 %a, ptr %state
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}

; O2-LABEL: @small(
; O2-NOT: lver
; O2: ret void
define void @small(ptr %state, ptr %in, i32 %n) optsize {
entry:
  %c = icmp sgt i32 %n, 0
  br i1 %c, label %for.body, label %exit

for.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %for.body ]
  %p = getelementptr inbounds i32, ptr %in, i32 %i
  %v = load i32, ptr %p
  %s = load i32, ptr %state
  %m = mul i32 %s, 31
  %a = add i32 %m, %v
  store i32 %a, ptr %state
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %for.body

exit:
  ret void
}
