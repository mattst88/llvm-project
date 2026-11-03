; RUN: opt -passes='default<O2>' -S -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: opt -passes='default<O2>' -alpha-lvlicm-depth=2 -S -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s --check-prefix=DEPTH2

; A matrix multiply's innermost loop is at depth 3.  It is versioned on the
; output aliasing the inputs, and the unaliased copy keeps the output element in
; a register.

; CHECK-LABEL: @multiply(
; CHECK: lver.check:
; CHECK: k.body:
; CHECK-NOT: store double
; CHECK: br i1 {{.*}}, label %{{.*}}, label %k.body
; DEPTH2-LABEL: @multiply(
; DEPTH2-NOT: lver.check
; DEPTH2: ret void
define void @multiply(ptr %c, ptr %a, ptr %b, i64 %n) {
entry:
  %g = icmp sgt i64 %n, 0
  br i1 %g, label %i.body, label %exit

i.body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %i.latch ]
  %cr = mul i64 %i, %n
  br label %j.body

j.body:
  %j = phi i64 [ 0, %i.body ], [ %j.next, %j.latch ]
  %ci = add i64 %cr, %j
  %cp = getelementptr double, ptr %c, i64 %ci
  br label %k.body

k.body:
  %k = phi i64 [ 0, %j.body ], [ %k.next, %k.body ]
  %ai = add i64 %cr, %k
  %ap = getelementptr double, ptr %a, i64 %ai
  %bi0 = mul i64 %k, %n
  %bi = add i64 %bi0, %j
  %bp = getelementptr double, ptr %b, i64 %bi
  %av = load double, ptr %ap
  %bv = load double, ptr %bp
  %m = fmul double %av, %bv
  %cv = load double, ptr %cp
  %s = fadd double %cv, %m
  store double %s, ptr %cp
  %k.next = add nuw nsw i64 %k, 1
  %k.c = icmp eq i64 %k.next, %n
  br i1 %k.c, label %j.latch, label %k.body

j.latch:
  %j.next = add nuw nsw i64 %j, 1
  %j.c = icmp eq i64 %j.next, %n
  br i1 %j.c, label %i.latch, label %j.body

i.latch:
  %i.next = add nuw nsw i64 %i, 1
  %i.c = icmp eq i64 %i.next, %n
  br i1 %i.c, label %exit, label %i.body

exit:
  ret void
}
