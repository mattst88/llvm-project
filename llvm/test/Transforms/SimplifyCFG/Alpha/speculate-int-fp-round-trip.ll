; RUN: opt -passes=simplifycfg -S %s | FileCheck %s

target datalayout = "e-m:e-p:64:64-i64:64-i128:128-n64-S128"
target triple = "alpha-unknown-linux-gnu"

; An integer accumulator updated through a float only when a rare condition
; holds (FreeBench fourinarow's value()).  Speculated, the itoft, cvtqs,
; multiply-add, cvttq and ftoit go on the loop-carried path of every
; iteration; ES47 ran the select version 2.7x slower.

; CHECK-LABEL: @accum(
; CHECK: br i1 %hit, label %then, label %latch
; CHECK: then:
; CHECK-NEXT: sitofp
; CHECK-NOT: select
define i32 @accum(i64 %b, float %mod) {
entry:
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %latch ]
  %v = phi i32 [ 0, %entry ], [ %v.next, %latch ]
  %m = shl i64 15, %i
  %and = and i64 %b, %m
  %hit = icmp eq i64 %and, %m
  br i1 %hit, label %then, label %latch

then:
  %f = sitofp i32 %v to float
  %r = call float @llvm.fmuladd.f32(float %mod, float 1.0e3, float %f)
  %c = fptosi float %r to i32
  br label %latch

latch:
  %v.next = phi i32 [ %c, %then ], [ %v, %loop ]
  %i.next = add i64 %i, 1
  %done = icmp eq i64 %i.next, 21
  br i1 %done, label %exit, label %loop

exit:
  ret i32 %v.next
}

; A single conversion is still cheap enough to speculate.

; CHECK-LABEL: @one(
; CHECK: select
define double @one(i1 %c, i64 %x, double %y) {
entry:
  br i1 %c, label %then, label %join

then:
  %f = sitofp i64 %x to double
  br label %join

join:
  %r = phi double [ %f, %then ], [ %y, %entry ]
  ret double %r
}

declare float @llvm.fmuladd.f32(float, float, float)
