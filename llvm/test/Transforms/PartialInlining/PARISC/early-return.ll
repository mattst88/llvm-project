; RUN: opt -passes='default<O2>' -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s

; The caller takes the early return of @work itself, and calls only an outlined
; copy of the rest.
; CHECK-LABEL: @caller(
; CHECK: icmp eq ptr %p, null
; CHECK: call void @work.{{.*}}(
define void @caller(ptr %p, ptr %q) {
  call void @work(ptr %p, ptr %q)
  ret void
}

define internal void @work(ptr %p, ptr %q) {
entry:
  %c = icmp eq ptr %p, null
  br i1 %c, label %exit, label %body

body:
  %v = load i32, ptr %p
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  call void @ext(i32 %v)
  store i32 %v, ptr %q
  br label %exit

exit:
  ret void
}

define void @caller2(ptr %p, ptr %q) {
  call void @work(ptr %p, ptr %q)
  ret void
}

declare void @ext(i32)
