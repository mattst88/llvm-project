; RUN: opt -passes='tailcallelim<nested-only>' -S < %s | FileCheck %s
; RUN: opt -passes='tailcallelim<nested-only>' -print-pipeline-passes \
; RUN:   -disable-output < %s | FileCheck %s --check-prefix=PIPELINE

; PIPELINE: tailcallelim<nested-only>

; Ackermann: the returned self call takes another self call's result as an
; argument. Its tail calls become a loop.
define i32 @ack(i32 %m, i32 %n) {
; CHECK-LABEL: define i32 @ack(
; CHECK: tailrecurse:
; CHECK: call i32 @ack(
; CHECK-NOT: call i32 @ack(
; CHECK: ret i32
entry:
  %mz = icmp eq i32 %m, 0
  br i1 %mz, label %base, label %notbase

notbase:
  %m1 = sub i32 %m, 1
  %nz = icmp eq i32 %n, 0
  br i1 %nz, label %nzero, label %rec

nzero:
  %r0 = call i32 @ack(i32 %m1, i32 1)
  ret i32 %r0

rec:
  %n1 = sub i32 %n, 1
  %inner = call i32 @ack(i32 %m, i32 %n1)
  %outer = call i32 @ack(i32 %m1, i32 %inner)
  ret i32 %outer

base:
  %res = add i32 %n, 1
  ret i32 %res
}

; The returned self call's argument comes from a phi of another self call.
define i32 @ack_phi(i32 %m, i32 %n, i1 %c) {
; CHECK-LABEL: define i32 @ack_phi(
; CHECK: tailrecurse:
; CHECK: ret i32
entry:
  %mz = icmp eq i32 %m, 0
  br i1 %mz, label %base, label %notbase

notbase:
  %m1 = sub i32 %m, 1
  br i1 %c, label %inner, label %join

inner:
  %n1 = sub i32 %n, 1
  %r = call i32 @ack_phi(i32 %m, i32 %n1, i1 %c)
  br label %join

join:
  %arg = phi i32 [ %r, %inner ], [ 1, %notbase ]
  %outer = call i32 @ack_phi(i32 %m1, i32 %arg, i1 %c)
  ret i32 %outer

base:
  %res = add i32 %n, 1
  ret i32 %res
}

; Plain tail recursion is left for the pass's later, unrestricted run.
define i32 @count(i32 %n) {
; CHECK-LABEL: define i32 @count(
; CHECK-NOT: tailrecurse
; CHECK: call i32 @count(
; CHECK: ret i32
entry:
  %z = icmp eq i32 %n, 0
  br i1 %z, label %done, label %rec

rec:
  %n1 = sub i32 %n, 1
  %r = call i32 @count(i32 %n1)
  ret i32 %r

done:
  ret i32 0
}

; Tree recursion whose results are combined, not nested, is left alone too.
define i32 @fib(i32 %n) {
; CHECK-LABEL: define i32 @fib(
; CHECK-NOT: tailrecurse
; CHECK: call i32 @fib(
; CHECK: call i32 @fib(
; CHECK: ret i32
entry:
  %small = icmp ult i32 %n, 2
  br i1 %small, label %done, label %rec

rec:
  %n1 = sub i32 %n, 1
  %a = call i32 @fib(i32 %n1)
  %n2 = sub i32 %n, 2
  %b = call i32 @fib(i32 %n2)
  %s = add i32 %a, %b
  ret i32 %s

done:
  ret i32 %n
}

; The nested result is used, but the outer call's result is not returned.
define i32 @not_returned(i32 %m, i32 %n) {
; CHECK-LABEL: define i32 @not_returned(
; CHECK-NOT: tailrecurse
; CHECK: ret i32
entry:
  %mz = icmp eq i32 %m, 0
  br i1 %mz, label %base, label %rec

rec:
  %m1 = sub i32 %m, 1
  %inner = call i32 @not_returned(i32 %m1, i32 %n)
  %outer = call i32 @not_returned(i32 %m1, i32 %inner)
  %res1 = add i32 %outer, 1
  ret i32 %res1

base:
  ret i32 %n
}
