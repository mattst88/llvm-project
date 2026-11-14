; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-min-jump-table-entries=4 \
; RUN:   < %s | FileCheck %s --check-prefix=TABLE

; A jump table's jmp waits on the load of its entry and is predicted only from
; its last target, so below ten cases a switch is lowered as a compare tree,
; whose conditional branches the branch history learns.

declare void @a()
declare void @b()
declare void @c()
declare void @d()
declare void @e()
declare void @f()
declare void @g()
declare void @h()
declare void @i()
declare void @j()

; CHECK-LABEL: four:
; CHECK-NOT:   jmp
; CHECK:       .end four
; TABLE-LABEL: four:
; TABLE:       jmp $31, ($
define void @four(i32 %x) {
entry:
  switch i32 %x, label %ret [
    i32 0, label %la
    i32 1, label %lb
    i32 2, label %lc
    i32 3, label %ld
  ]
la:
  call void @a()
  br label %ret
lb:
  call void @b()
  br label %ret
lc:
  call void @c()
  br label %ret
ld:
  call void @d()
  br label %ret
ret:
  ret void
}

; CHECK-LABEL: ten:
; CHECK:       jmp $31, ($
define void @ten(i32 %x) {
entry:
  switch i32 %x, label %ret [
    i32 0, label %la
    i32 1, label %lb
    i32 2, label %lc
    i32 3, label %ld
    i32 4, label %le
    i32 5, label %lf
    i32 6, label %lg
    i32 7, label %lh
    i32 8, label %li
    i32 9, label %lj
  ]
la:
  call void @a()
  br label %ret
lb:
  call void @b()
  br label %ret
lc:
  call void @c()
  br label %ret
ld:
  call void @d()
  br label %ret
le:
  call void @e()
  br label %ret
lf:
  call void @f()
  br label %ret
lg:
  call void @g()
  br label %ret
lh:
  call void @h()
  br label %ret
li:
  call void @i()
  br label %ret
lj:
  call void @j()
  br label %ret
ret:
  ret void
}
