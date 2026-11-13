; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 \
; RUN:   -passes=loop-data-prefetch -S < %s | FileCheck %s
; RUN: opt -mtriple=alpha-unknown-linux-gnu -mcpu=ev5 \
; RUN:   -passes=loop-data-prefetch -S < %s | FileCheck %s --check-prefix=EV5

; EV5-LABEL: define void @stream(
; EV5-NOT: call void @llvm.prefetch

; A stream of doubles is prefetched 300 instructions' worth of passes ahead.
define void @stream(ptr %a, i64 %n) {
; CHECK-LABEL: define void @stream(
; CHECK:         call void @llvm.prefetch.p0(ptr {{.*}}, i32 0, i32 3, i32 1)
; CHECK-NOT:     call void @llvm.prefetch
; CHECK:         ret void
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi double [ 0.0, %entry ], [ %s.next, %loop ]
  %p = getelementptr inbounds double, ptr %a, i64 %i
  %v = load double, ptr %p, align 8
  %s.next = fadd double %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  store double %s.next, ptr %a, align 8
  ret void
}

; A stride under a quadword gets no prefetch.
define i32 @bytes(ptr %a, i64 %n) {
; CHECK-LABEL: define i32 @bytes(
; CHECK-NOT:     call void @llvm.prefetch
; CHECK:         ret i32
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi i32 [ 0, %entry ], [ %s.next, %loop ]
  %p = getelementptr inbounds i32, ptr %a, i64 %i
  %v = load i32, ptr %p, align 4
  %s.next = add i32 %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret i32 %s.next
}

; Nor does a stride that is not a constant.
define void @runtime_stride(ptr %a, i64 %n, i64 %step) {
; CHECK-LABEL: define void @runtime_stride(
; CHECK-NOT:     call void @llvm.prefetch
; CHECK:         ret void
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi double [ 0.0, %entry ], [ %s.next, %loop ]
  %p = getelementptr inbounds double, ptr %a, i64 %i
  %v = load double, ptr %p, align 8
  %s.next = fadd double %s, %v
  %i.next = add nsw i64 %i, %step
  %done = icmp sge i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  store double %s.next, ptr %a, align 8
  ret void
}

; A loop that walks the same 512 bytes each time gets no prefetch...
define void @same_small_range(ptr %a, ptr %b, i64 %m) {
; CHECK-LABEL: define void @same_small_range(
; CHECK-NOT:     call void @llvm.prefetch
; CHECK:         ret void
entry:
  br label %outer

outer:
  %j = phi i64 [ 0, %entry ], [ %j.next, %inner.exit ]
  br label %inner

inner:
  %i = phi i64 [ 0, %outer ], [ %i.next, %inner ]
  %s = phi double [ 0.0, %outer ], [ %s.next, %inner ]
  %p = getelementptr inbounds double, ptr %a, i64 %i
  %v = load double, ptr %p, align 8
  %s.next = fadd double %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, 64
  br i1 %done, label %inner.exit, label %inner

inner.exit:
  %q = getelementptr inbounds double, ptr %b, i64 %j
  store double %s.next, ptr %q, align 8
  %j.next = add nuw nsw i64 %j, 1
  %outer.done = icmp eq i64 %j.next, %m
  br i1 %outer.done, label %exit, label %outer

exit:
  ret void
}

; ...but one that moves on to the next 512 bytes each time does.
define void @moving_small_range(ptr %a, ptr %b, i64 %m) {
; CHECK-LABEL: define void @moving_small_range(
; CHECK:         call void @llvm.prefetch
; CHECK:         ret void
entry:
  br label %outer

outer:
  %j = phi i64 [ 0, %entry ], [ %j.next, %inner.exit ]
  %row = mul nuw nsw i64 %j, 64
  br label %inner

inner:
  %i = phi i64 [ 0, %outer ], [ %i.next, %inner ]
  %s = phi double [ 0.0, %outer ], [ %s.next, %inner ]
  %k = add nuw nsw i64 %row, %i
  %p = getelementptr inbounds double, ptr %a, i64 %k
  %v = load double, ptr %p, align 8
  %s.next = fadd double %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, 64
  br i1 %done, label %inner.exit, label %inner

inner.exit:
  %q = getelementptr inbounds double, ptr %b, i64 %j
  store double %s.next, ptr %q, align 8
  %j.next = add nuw nsw i64 %j, 1
  %outer.done = icmp eq i64 %j.next, %m
  br i1 %outer.done, label %exit, label %outer

exit:
  ret void
}

; Nine streams are more than the 21364 can have in flight: none is prefetched.
define double @nine_streams(ptr %a, i64 %n) {
; CHECK-LABEL: define double @nine_streams(
; CHECK-NOT:     call void @llvm.prefetch
; CHECK:         ret double
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi double [ 0.0, %entry ], [ %s8, %loop ]
  %p0 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 0
  %p1 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 16
  %p2 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 32
  %p3 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 48
  %p4 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 64
  %p5 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 80
  %p6 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 96
  %p7 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 112
  %p8 = getelementptr inbounds [128 x double], ptr %a, i64 %i, i64 127
  %v0 = load double, ptr %p0, align 8
  %v1 = load double, ptr %p1, align 8
  %v2 = load double, ptr %p2, align 8
  %v3 = load double, ptr %p3, align 8
  %v4 = load double, ptr %p4, align 8
  %v5 = load double, ptr %p5, align 8
  %v6 = load double, ptr %p6, align 8
  %v7 = load double, ptr %p7, align 8
  %v8 = load double, ptr %p8, align 8
  %s0 = fadd double %s, %v0
  %s1 = fadd double %s0, %v1
  %s2 = fadd double %s1, %v2
  %s3 = fadd double %s2, %v3
  %s4 = fadd double %s3, %v4
  %s5 = fadd double %s4, %v5
  %s6 = fadd double %s5, %v6
  %s7 = fadd double %s6, %v7
  %s8 = fadd double %s7, %v8
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret double %s8
}

; A column of a 1024-float matrix: lines 4 KB apart fall in 8 of the 512
; sets, which hold 16 of them, fewer than the prefetches in flight.  Each
; would evict an earlier one before its load came, as in VersaBench's bmm.
define void @column(ptr %a, i64 %n) {
; CHECK-LABEL: define void @column(
; CHECK-NOT:     call void @llvm.prefetch
; CHECK:         ret void
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi float [ 0.0, %entry ], [ %s.next, %loop ]
  %p = getelementptr inbounds [1024 x float], ptr %a, i64 %i
  %v = load float, ptr %p, align 4
  %s.next = fadd float %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  store float %s.next, ptr %a, align 4
  ret void
}

; Padding a row by two floats spreads the column over every set.
define void @padded_column(ptr %a, i64 %n) {
; CHECK-LABEL: define void @padded_column(
; CHECK:         call void @llvm.prefetch.p0(ptr {{.*}}, i32 0, i32 3, i32 1)
; CHECK:         ret void
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %s = phi float [ 0.0, %entry ], [ %s.next, %loop ]
  %p = getelementptr inbounds [1026 x float], ptr %a, i64 %i
  %v = load float, ptr %p, align 4
  %s.next = fadd float %s, %v
  %i.next = add nuw nsw i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  store float %s.next, ptr %a, align 4
  ret void
}
