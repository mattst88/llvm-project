; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -relocation-model=pic < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -relocation-model=pic \
; RUN:   -parisc-enable-thread-dispatch-table=false < %s | FileCheck %s --check-prefix=OFF

; A tail-calling interpreter: every handler, and the error label they share,
; is given the table's address in the register after its arguments (%r6) and
; dispatches through it, with no load from the linkage table and no plabel
; test.  The interpreter's entry passes the table itself.

@table = internal unnamed_addr constant [2 x ptr] [ptr @op_add, ptr @op_ret]
@other = internal unnamed_addr constant [2 x ptr] [ptr @c_add, ptr @c_ret]

declare void @f(ptr)

; CHECK-LABEL: op_add:
; CHECK-NOT: INSTRUCTION
; CHECK-NOT: addil
; CHECK: ldwx,s %r{{[0-9]+}}(%r6), [[T:%r[0-9]+]]
; CHECK-NOT: bb,
; CHECK: bv,n %r0([[T]])
; OFF-LABEL: op_add:
; OFF: addil LT'table, %r19
define internal preserve_nonecc ptr @op_add(ptr %pc, i32 %acc) {
entry:
  %op = load i8, ptr %pc
  %acc1 = add i32 %acc, 1
  %neg = icmp slt i32 %acc1, 0
  br i1 %neg, label %err, label %next

err:
  %r = musttail call preserve_nonecc ptr @error(ptr %pc, i32 %acc1)
  ret ptr %r

next:
  %pc1 = getelementptr i8, ptr %pc, i32 1
  %idx = zext i8 %op to i32
  %slot = getelementptr [4 x i8], ptr @table, i32 %idx
  %h = load ptr, ptr %slot
  %r2 = musttail call preserve_nonecc ptr %h(ptr %pc1, i32 %acc1)
  ret ptr %r2
}

; The error label is not in the table, but takes the table too.
; CHECK-LABEL: error:
; CHECK-NOT: addil
; CHECK: ldw 4(%r6), [[T:%r[0-9]+]]
; CHECK: bv,n %r0([[T]])
define internal preserve_nonecc ptr @error(ptr %pc, i32 %acc) {
  call void @f(ptr %pc)
  %slot = getelementptr [4 x i8], ptr @table, i32 1
  %h = load ptr, ptr %slot
  %r = musttail call preserve_nonecc ptr %h(ptr %pc, i32 0)
  ret ptr %r
}

define internal preserve_nonecc ptr @op_ret(ptr %pc, i32 %acc) {
  ret ptr %pc
}

; The entry passes the table's own address.
; CHECK-LABEL: run:
; CHECK: addil LT'table, %r19
; CHECK: ldw RT'table(%r1), %r6
define ptr @run(ptr %pc) {
  %op = load i8, ptr %pc
  %idx = zext i8 %op to i32
  %slot = getelementptr [4 x i8], ptr @table, i32 %idx
  %h = load ptr, ptr %slot
  %r = call preserve_nonecc ptr %h(ptr %pc, i32 0)
  ret ptr %r
}

; A table whose handlers are also stored elsewhere is left alone.
; CHECK-LABEL: c_add:
; CHECK: addil LT'other, %r19
define internal preserve_nonecc ptr @c_add(ptr %pc, i32 %acc) {
  %op = load i8, ptr %pc
  %idx = zext i8 %op to i32
  %slot = getelementptr [4 x i8], ptr @other, i32 %idx
  %h = load ptr, ptr %slot
  %r = musttail call preserve_nonecc ptr %h(ptr %pc, i32 %acc)
  ret ptr %r
}

define internal preserve_nonecc ptr @c_ret(ptr %pc, i32 %acc) {
  ret ptr %pc
}

define ptr @run_other(ptr %pc, ptr %out) {
  store ptr @c_ret, ptr %out
  %op = load i8, ptr %pc
  %idx = zext i8 %op to i32
  %slot = getelementptr [4 x i8], ptr @other, i32 %idx
  %h = load ptr, ptr %slot
  %r = call preserve_nonecc ptr %h(ptr %pc, i32 0)
  ret ptr %r
}

; The table holds code addresses, not plabels.
; CHECK-LABEL: table:
; CHECK-NEXT: .long op_add
; CHECK-NEXT: .long op_ret
