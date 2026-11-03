; A test of one bit against zero is sunk next to its branch, where it is a bb,
; rather than left as an and whose result lives across the call between.  A
; mask of more than one bit stays where it was.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs \
; RUN:   < %s | FileCheck %s

; CHECK-LABEL: sink:
; CHECK-NOT:     and
; CHECK:         b,l f, %r2
; CHECK-NOT:     and
; CHECK:         bb,>= %r{{[0-9]+}}, 17,
; CHECK-LABEL: nosink:
; CHECK:         b,l f, %r2
; CHECK-NEXT:    and
; CHECK:         comb,=
declare void @f()
declare void @g()

define void @sink(ptr %p, i32 %n) {
entry:
  %w = load i32, ptr %p
  %and = and i32 %w, 16384
  %c = icmp sgt i32 %n, 0
  br i1 %c, label %call, label %out

call:
  call void @f()
  %t = icmp ne i32 %and, 0
  br i1 %t, label %then, label %out

then:
  call void @g()
  br label %out

out:
  ret void
}

define void @nosink(ptr %p, i32 %n) {
entry:
  %w = load i32, ptr %p
  %and = and i32 %w, 12288
  %c = icmp sgt i32 %n, 0
  br i1 %c, label %call, label %out

call:
  call void @f()
  %t = icmp ne i32 %and, 0
  br i1 %t, label %then, label %out

then:
  call void @g()
  br label %out

out:
  ret void
}
