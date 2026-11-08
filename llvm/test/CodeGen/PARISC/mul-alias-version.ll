; RUN: opt -mtriple=hppa2.0-unknown-linux-gnu -passes=parisc-mul-alias-version -S < %s | FileCheck %s

; CPython's digit multiply: carry += *pz + *pb++ * f; *pz++ = carry & MASK;
; carry >>= 30. The loads of pb may alias the stores to pz, so the loop runs
; behind a check, its accesses marked no-alias.
; CHECK-LABEL: define void @digits(
; CHECK: loop.lver.check:
; CHECK: br i1 %{{.*}}, label %loop.ph.lver.orig, label %loop.ph
; CHECK: loop.lver.orig:
; CHECK-NOT: !noalias
; CHECK: loop:
; CHECK: load i32, ptr %pb, align 4, !alias.scope ![[B:[0-9]+]]
; CHECK: store i32 %m, ptr %pz, align 4, !alias.scope !{{[0-9]+}}, !noalias ![[B]]
define void @digits(ptr %z, ptr %b, i32 %fw, i32 %n) {
entry:
  %f = zext i32 %fw to i64
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %carry = phi i64 [ 0, %entry ], [ %carry.next, %loop ]
  %pz = getelementptr inbounds i32, ptr %z, i32 %i
  %pb = getelementptr inbounds i32, ptr %b, i32 %i
  %zv = load i32, ptr %pz
  %bv = load i32, ptr %pb
  %zx = zext i32 %zv to i64
  %bx = zext i32 %bv to i64
  %prod = mul i64 %bx, %f
  %s0 = add i64 %carry, %zx
  %s1 = add i64 %s0, %prod
  %lo = trunc i64 %s1 to i32
  %m = and i32 %lo, 1073741823
  store i32 %m, ptr %pz
  %carry.next = lshr i64 %s1, 30
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; A 64-bit multiply of a word by a value that may be wider is a library call,
; not xmpyu: no versioning.
; CHECK-LABEL: define void @wide(
; CHECK-NOT: lver
; CHECK: ret void
define void @wide(ptr %z, ptr %b, i64 %f, i32 %n) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %pz = getelementptr inbounds i32, ptr %z, i32 %i
  %pb = getelementptr inbounds i32, ptr %b, i32 %i
  %bv = load i32, ptr %pb
  %bx = zext i32 %bv to i64
  %prod = mul i64 %bx, %f
  %lo = trunc i64 %prod to i32
  store i32 %lo, ptr %pz
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; A multiply by a constant is shifts and adds.
; CHECK-LABEL: define void @const(
; CHECK-NOT: lver
; CHECK: ret void
define void @const(ptr %z, ptr %b, i32 %n) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %pz = getelementptr inbounds i32, ptr %z, i32 %i
  %pb = getelementptr inbounds i32, ptr %b, i32 %i
  %bv = load i32, ptr %pb
  %prod = mul i32 %bv, 1000
  store i32 %prod, ptr %pz
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; Pointers known apart need no check.
; CHECK-LABEL: define void @apart(
; CHECK-NOT: lver
; CHECK: ret void
define void @apart(ptr noalias %z, ptr noalias %b, i32 %k, i32 %n) {
entry:
  br label %loop

loop:
  %i = phi i32 [ 0, %entry ], [ %i.next, %loop ]
  %pz = getelementptr inbounds i32, ptr %z, i32 %i
  %pb = getelementptr inbounds i32, ptr %b, i32 %i
  %bv = load i32, ptr %pb
  %prod = mul i32 %bv, %k
  store i32 %prod, ptr %pz
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}

; for (k = 0; k < n; k++) { strides[k] = sd; sd *= shape[k]; }: each multiply
; waits for the one before anyway.
; CHECK-LABEL: define void @strides(
; CHECK-NOT: lver
; CHECK: ret void
define void @strides(ptr %strides, ptr %shape, i32 %n) {
entry:
  br label %loop

loop:
  %k = phi i32 [ 0, %entry ], [ %k.next, %loop ]
  %sd = phi i32 [ 4, %entry ], [ %sd.next, %loop ]
  %ps = getelementptr inbounds i32, ptr %strides, i32 %k
  %ph = getelementptr inbounds i32, ptr %shape, i32 %k
  store i32 %sd, ptr %ps
  %h = load i32, ptr %ph
  %sd.next = mul i32 %sd, %h
  %k.next = add nuw nsw i32 %k, 1
  %done = icmp eq i32 %k.next, %n
  br i1 %done, label %exit, label %loop

exit:
  ret void
}
