; RUN: opt -passes='default<O2>' -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s
; RUN: opt -passes='default<O2>' -licm-versioning-max-depth-threshold=2 -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s --check-prefix=DEPTH2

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
define void @multiply(ptr %c, ptr %a, ptr %b, i32 %n) {
entry:
  %g = icmp sgt i32 %n, 0
  br i1 %g, label %i.body, label %exit

i.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %i.latch ]
  %cr = mul i32 %i, %n
  br label %j.body

j.body:
  %j = phi i32 [ 0, %i.body ], [ %j.next, %j.latch ]
  %ci = add i32 %cr, %j
  %cp = getelementptr double, ptr %c, i32 %ci
  br label %k.body

k.body:
  %k = phi i32 [ 0, %j.body ], [ %k.next, %k.body ]
  %ai = add i32 %cr, %k
  %ap = getelementptr double, ptr %a, i32 %ai
  %bi0 = mul i32 %k, %n
  %bi = add i32 %bi0, %j
  %bp = getelementptr double, ptr %b, i32 %bi
  %av = load double, ptr %ap
  %bv = load double, ptr %bp
  %m = fmul double %av, %bv
  %cv = load double, ptr %cp
  %s = fadd double %cv, %m
  store double %s, ptr %cp
  %k.next = add nuw nsw i32 %k, 1
  %k.c = icmp eq i32 %k.next, %n
  br i1 %k.c, label %j.latch, label %k.body

j.latch:
  %j.next = add nuw nsw i32 %j, 1
  %j.c = icmp eq i32 %j.next, %n
  br i1 %j.c, label %i.latch, label %j.body

i.latch:
  %i.next = add nuw nsw i32 %i, 1
  %i.c = icmp eq i32 %i.next, %n
  br i1 %i.c, label %exit, label %i.body

exit:
  ret void
}
