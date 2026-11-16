; RUN: opt < %s -aa-pipeline=basic-aa -passes=aa-eval -print-all-alias-modref-info -disable-output 2>&1 | FileCheck %s

@g = global [16 x i8] zeroinitializer

; %p is a pointer phi whose roots are an argument, a global and a load; none
; of them can be the uncaptured alloca %a.
; CHECK-LABEL: Function: web
; CHECK: NoAlias: i32* %a, i32* %q
define i32 @web(ptr %arg, ptr %pp, i1 %c, i32 %n) {
entry:
  %a = alloca i32
  store i32 0, ptr %a
  %ld = load ptr, ptr %pp
  br label %loop

loop:
  %p = phi ptr [ %arg, %entry ], [ %next, %latch ]
  %q = getelementptr i8, ptr %p, i32 4
  %v = load i32, ptr %q
  store i32 %v, ptr %a
  br i1 %c, label %a.blk, label %b.blk

a.blk:
  %p1 = getelementptr i8, ptr %p, i32 %n
  br label %latch

b.blk:
  %sel = select i1 %c, ptr @g, ptr %ld
  br label %latch

latch:
  %next = phi ptr [ %p1, %a.blk ], [ %sel, %b.blk ]
  %done = icmp eq i32 %v, 0
  br i1 %done, label %exit, label %loop

exit:
  %r = load i32, ptr %a
  ret i32 %r
}

; The alloca is one of the web's roots.
; CHECK-LABEL: Function: root
; CHECK: MayAlias: i32* %a, i32* %q
define i32 @root(ptr %arg, i1 %c) {
entry:
  %a = alloca [2 x i32]
  br label %loop

loop:
  %p = phi ptr [ %arg, %entry ], [ %a, %loop ]
  %q = getelementptr i8, ptr %p, i32 4
  store i32 1, ptr %a
  %v = load i32, ptr %q
  br i1 %c, label %loop, label %exit

exit:
  ret i32 %v
}

; The alloca is captured, so a load may return it.
; CHECK-LABEL: Function: captured
; CHECK: MayAlias: i32* %a, i32* %q
define i32 @captured(ptr %arg, ptr %pp, i1 %c) {
entry:
  %a = alloca i32
  store ptr %a, ptr %pp
  %ld = load ptr, ptr %pp
  br label %loop

loop:
  %p = phi ptr [ %arg, %entry ], [ %ld, %loop ]
  %q = getelementptr i8, ptr %p, i32 4
  store i32 1, ptr %a
  %v = load i32, ptr %q
  br i1 %c, label %loop, label %exit

exit:
  ret i32 %v
}
