; RUN: opt -passes=inline -inline-self-recursion -inline-self-recursion-depth=1 \
; RUN:   -inline-nested-recursion-depth=1 -S < %s | FileCheck %s
; RUN: opt -passes=inline -inline-self-recursion -inline-self-recursion-depth=1 \
; RUN:   -inline-nested-recursion-depth=2 -S < %s | FileCheck %s --check-prefix=NESTED

%node = type { i32, ptr, ptr }

; Tree recursion: two self calls, neither in a cycle. Both are inlined; the
; second copies the first's inlined body too.
define i32 @tree_sum(ptr %t) {
; CHECK-LABEL: define i32 @tree_sum(
; CHECK-NOT: call i32 @tree_sum(ptr %l)
; CHECK-NOT: call i32 @tree_sum(ptr %r)
; CHECK: call i32 @tree_sum(ptr %l.i), !inline_history
; CHECK: call i32 @tree_sum(ptr %r.i), !inline_history
; CHECK: ret i32
entry:
  %isnull = icmp eq ptr %t, null
  br i1 %isnull, label %done, label %rec

rec:
  %lp = getelementptr inbounds %node, ptr %t, i32 0, i32 1
  %l = load ptr, ptr %lp
  %lv = call i32 @tree_sum(ptr %l)
  %rp = getelementptr inbounds %node, ptr %t, i32 0, i32 2
  %r = load ptr, ptr %rp
  %rv = call i32 @tree_sum(ptr %r)
  %v = load i32, ptr %t
  %s1 = add i32 %lv, %rv
  %s2 = add i32 %s1, %v
  br label %done

done:
  %res = phi i32 [ 0, %entry ], [ %s2, %rec ]
  ret i32 %res
}

; Other callers do not get a copy of the recursion.
define i32 @tree_caller(ptr %t) {
; CHECK-LABEL: define i32 @tree_caller(
; CHECK: call i32 @tree_sum(ptr %t)
  %v = call i32 @tree_sum(ptr %t)
  ret i32 %v
}

; Accumulator recursion is left for tail-call elimination.
define i32 @acc(i32 %x) {
; CHECK-LABEL: define i32 @acc(
; CHECK: call i32 @acc(i32 %sh)
; CHECK-NOT: call i32 @acc(
entry:
  %z = icmp eq i32 %x, 0
  br i1 %z, label %done, label %rec

rec:
  %lo = and i32 %x, 15
  %sh = lshr i32 %x, 4
  %c = call i32 @acc(i32 %sh)
  %s = add i32 %c, %lo
  br label %done

done:
  %res = phi i32 [ 0, %entry ], [ %s, %rec ]
  ret i32 %res
}

; Binary-search-tree insertion: two self calls, but both are tail calls, so each
; invocation makes at most one and tail-call elimination makes it a loop.
define void @bst_insert(i32 %n, ptr %t) {
; CHECK-LABEL: define void @bst_insert(
; CHECK: call void @bst_insert(i32 %n, ptr %l)
; CHECK: call void @bst_insert(i32 %n, ptr %r)
; CHECK-NOT: call void @bst_insert(
entry:
  %v = load i32, ptr %t
  %gt = icmp sgt i32 %n, %v
  br i1 %gt, label %left, label %right

left:
  %lp = getelementptr inbounds %node, ptr %t, i32 0, i32 1
  %l = load ptr, ptr %lp
  call void @bst_insert(i32 %n, ptr %l)
  br label %done

right:
  %rp = getelementptr inbounds %node, ptr %t, i32 0, i32 2
  %r = load ptr, ptr %rp
  call void @bst_insert(i32 %n, ptr %r)
  br label %done

done:
  ret void
}

; Two self calls combined by an add are tree recursion, not tail calls.
define i32 @fib(i32 %n) {
; CHECK-LABEL: define i32 @fib(
; CHECK-NOT: call i32 @fib(i32 %n1)
; CHECK-NOT: call i32 @fib(i32 %n2)
; CHECK: ret i32
entry:
  %small = icmp slt i32 %n, 2
  br i1 %small, label %done, label %rec

rec:
  %n1 = sub i32 %n, 1
  %a = call i32 @fib(i32 %n1)
  %n2 = sub i32 %n, 2
  %b = call i32 @fib(i32 %n2)
  %s = add i32 %a, %b
  br label %done

done:
  %res = phi i32 [ %n, %entry ], [ %s, %rec ]
  ret i32 %res
}

; Linear recursion whose result is used afterwards is inlined.
define ptr @walk(ptr %t) {
; CHECK-LABEL: define ptr @walk(
; CHECK-COUNT-1: call ptr @walk(
; CHECK-NOT: call ptr @walk(
; CHECK: ret ptr
entry:
  %pp = getelementptr inbounds %node, ptr %t, i32 0, i32 1
  %p = load ptr, ptr %pp
  %isnull = icmp eq ptr %p, null
  br i1 %isnull, label %done, label %rec

rec:
  %q = call ptr @walk(ptr %p)
  %qp = getelementptr inbounds %node, ptr %q, i32 0, i32 2
  %qc = load ptr, ptr %qp
  br label %done

done:
  %res = phi ptr [ null, %entry ], [ %qc, %rec ]
  ret ptr %res
}

; Ackermann after tail-call elimination: the inner self call sits in the loop
; that the outer tail calls became, which carries only the arguments. It is
; inlined.
; Each inlined copy brings its own copy of the loop and the nested call in it,
; which -inline-nested-recursion-depth counts separately from other self
; recursion: here three loops deep.
define i32 @ack(i32 %m, i32 %n) {
; NESTED-LABEL: define i32 @ack(
; NESTED: tailrecurse.i:
; NESTED: tailrecurse.i1:
; NESTED: tailrecurse.i.i:
; NESTED: call i32 @ack(i32 %m.tr.i.i, i32 %n1.i.i), !inline_history
; NESTED-NOT: call i32 @ack(
; NESTED: ret i32
; CHECK-LABEL: define i32 @ack(
; CHECK-NOT: call i32 @ack(i32 %m.tr, i32 %n1)
; CHECK: call i32 @ack(i32 %m.tr.i, i32 %n1.i), !inline_history
; CHECK-NOT: call i32 @ack(
; CHECK: ret i32
entry:
  br label %tailrecurse

tailrecurse:
  %m.tr = phi i32 [ %m, %entry ], [ %m1, %notbase ], [ %m1, %rec ]
  %n.tr = phi i32 [ %n, %entry ], [ 1, %notbase ], [ %r, %rec ]
  %mz = icmp eq i32 %m.tr, 0
  br i1 %mz, label %base, label %notbase

notbase:
  %m1 = sub i32 %m.tr, 1
  %nz = icmp eq i32 %n.tr, 0
  br i1 %nz, label %tailrecurse, label %rec

rec:
  %n1 = sub i32 %n.tr, 1
  %r = call i32 @ack(i32 %m.tr, i32 %n1)
  br label %tailrecurse

base:
  %res = add i32 %n.tr, 1
  ret i32 %res
}

; A loop entered with only the arguments, but the self call's result does not
; feed it: a loop the source wrote, not inlined.
define void @arg_loop(ptr %t, i32 %n) {
; CHECK-LABEL: define void @arg_loop(
; CHECK-COUNT-1: call void @arg_loop(
; CHECK-NOT: call void @arg_loop(
entry:
  br label %loop

loop:
  %p = phi ptr [ %t, %entry ], [ %next, %loop ]
  %k = phi i32 [ %n, %entry ], [ %k1, %loop ]
  %lp = getelementptr inbounds ptr, ptr %p, i32 1
  %l = load ptr, ptr %lp
  call void @arg_loop(ptr %l, i32 %k)
  %next = load ptr, ptr %p
  %k1 = add i32 %k, -1
  %c = icmp eq ptr %next, null
  br i1 %c, label %exit, label %loop

exit:
  ret void
}

; A self call inside a loop would copy the loop: not inlined.
define void @in_loop(ptr %t, i32 %n) {
; CHECK-LABEL: define void @in_loop(
; CHECK-COUNT-1: call void @in_loop(
; CHECK-NOT: call void @in_loop(
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %pp = getelementptr inbounds ptr, ptr %t, i32 %i
  %p = load ptr, ptr %pp
  call void @in_loop(ptr %p, i32 %n)
  %i.next = add i32 %i, 1
  %c = icmp slt i32 %i.next, %n
  br i1 %c, label %loop, label %exit

exit:
  ret void
}

; An inlined self call in a loop the source wrote, inside the loop that
; tail-call elimination made. Its result reaches a merge after it, say of a
; speculatively devirtualized call with the indirect one, which the source
; loop leads back to the call from, but which does not dominate it, so this is
; not a copy of nested recursion: not inlined.
define i32 @merge_in_loop(i32 %m, ptr %fp, ptr %out) {
; NESTED-LABEL: define i32 @merge_in_loop(
; NESTED: call i32 @merge_in_loop(i32 %i, ptr %fp, ptr %out), !inline_history
; NESTED-NOT: call i32 @merge_in_loop(
entry:
  br label %tailrecurse

tailrecurse:
  %m.tr = phi i32 [ %m, %entry ], [ %m1, %latch ]
  %mz = icmp eq i32 %m.tr, 0
  br i1 %mz, label %base, label %loop

loop:
  %i = phi i32 [ 0, %tailrecurse ], [ %i1, %merge ]
  %direct = icmp eq ptr %fp, @merge_in_loop
  br i1 %direct, label %self, label %indirect

self:
  %r = call i32 @merge_in_loop(i32 %i, ptr %fp, ptr %out), !inline_history !0
  br label %merge

indirect:
  %ri = call i32 %fp(i32 %i, ptr %fp, ptr %out)
  br label %merge

merge:
  %v = phi i32 [ %r, %self ], [ %ri, %indirect ]
  store i32 %v, ptr %out
  %i1 = add i32 %i, 1
  %more = icmp slt i32 %i1, %m.tr
  br i1 %more, label %loop, label %latch

latch:
  %m1 = sub i32 %m.tr, 1
  br label %tailrecurse

base:
  ret i32 0
}

!0 = !{ptr @merge_in_loop}

; Quicksort: two self calls, neither in a cycle, but the partition loop does
; the work and has no self call in it. Neither call is inlined.
define void @qsort_loop(ptr %a, i64 %n, ptr %less) {
; CHECK-LABEL: define void @qsort_loop(
; CHECK: call void @qsort_loop(ptr %a, i64 %i)
; CHECK: call void @qsort_loop(ptr %hi, i64 %rest)
; CHECK-NOT: !inline_history
; CHECK: ret void
entry:
  %small = icmp slt i64 %n, 2
  br i1 %small, label %done, label %part

part:
  %i = phi i64 [ 0, %entry ], [ %i.next, %part ]
  %p = getelementptr double, ptr %a, i64 %i
  %x = load double, ptr %p
  %lt = call i1 %less(double %x, double 0.0)
  %i.next = add i64 %i, 1
  br i1 %lt, label %part, label %rec

rec:
  call void @qsort_loop(ptr %a, i64 %i)
  %hi = getelementptr double, ptr %a, i64 %i.next
  %rest = sub i64 %n, %i.next
  call void @qsort_loop(ptr %hi, i64 %rest)
  br label %done

done:
  ret void
}
