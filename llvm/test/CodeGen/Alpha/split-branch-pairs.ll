; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -alpha-octaword-branch-split=false < %s \
; RUN:   | FileCheck %s --check-prefix=OFF

; After a call returns, the two conditional branches would share the octaword
; at offset 32; unops move the second into the next octaword.
; CHECK-LABEL: after_call:
; CHECK:       jsr $26, ($27), g
; CHECK-NEXT:  ldgp $29, 0($26)
; CHECK-NEXT:  beq $0, [[X:.LBB0_[0-9]+]]
; CHECK-NEXT:  # %bb.1:
; CHECK-NEXT:  cmpeq $0, 7, $0
; CHECK-NEXT:  unop
; CHECK-NEXT:  unop
; CHECK-NEXT:  beq $0,
; OFF-LABEL:   after_call:
; OFF-NOT:     unop
; OFF-LABEL:   .end after_call

; With no call or jump in front of them, the pair is left alone.
; CHECK-LABEL: no_call:
; CHECK-NOT:   unop
; CHECK-LABEL: .end no_call
declare i64 @g()
declare void @h(i64)

define void @after_call(i64 %a, i64 %b) {
entry:
  %r = call i64 @g()
  %c1 = icmp eq i64 %r, 0
  br i1 %c1, label %x, label %t1
t1:
  %c2 = icmp eq i64 %r, 7
  br i1 %c2, label %y, label %z
x:
  call void @h(i64 1)
  ret void
y:
  call void @h(i64 2)
  ret void
z:
  call void @h(i64 3)
  ret void
}

define void @no_call(i64 %r) {
entry:
  %c1 = icmp eq i64 %r, 0
  br i1 %c1, label %x, label %t1
t1:
  %c2 = icmp eq i64 %r, 7
  br i1 %c2, label %y, label %z
x:
  call void @h(i64 1)
  ret void
y:
  call void @h(i64 2)
  ret void
z:
  call void @h(i64 3)
  ret void
}
