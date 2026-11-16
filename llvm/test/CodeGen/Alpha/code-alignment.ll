; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=OBJ

; The 21264 fetches an aligned octaword of four instructions at a time, so
; functions and loop headers are aligned to 16 bytes, as GCC aligns them.  A
; function optimized for size is only aligned to an instruction.

; CHECK-LABEL: .globl one
; CHECK:       .p2align 2
; CHECK-NEXT:  .prefalign 4, .Lfunc_end0, nop
; CHECK-LABEL: one:
define i64 @one(i64 %x) {
  %r = add i64 %x, 1
  ret i64 %r
}

; CHECK-LABEL: loop:
; CHECK:       .p2align 4
; CHECK-NEXT:  .LBB1_{{[0-9]+}}: # %body
define void @loop(ptr %p, i64 %n) {
entry:
  %z = icmp eq i64 %n, 0
  br i1 %z, label %exit, label %body
body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %body ]
  %a = getelementptr i64, ptr %p, i64 %i
  store i64 %i, ptr %a
  %i.next = add i64 %i, 1
  %c = icmp eq i64 %i.next, %n
  br i1 %c, label %exit, label %body
exit:
  ret void
}

; CHECK-LABEL: .globl small
; CHECK:       .p2align 2
; CHECK-NOT:   .prefalign
; CHECK-LABEL: small:
; CHECK-NOT:   .p2align
; CHECK:       .Lfunc_end2:
define void @small(ptr %p, i64 %n) optsize {
entry:
  %z = icmp eq i64 %n, 0
  br i1 %z, label %exit, label %body
body:
  %i = phi i64 [ 0, %entry ], [ %i.next, %body ]
  %a = getelementptr i64, ptr %p, i64 %i
  store i64 %i, ptr %a
  %i.next = add i64 %i, 1
  %c = icmp eq i64 %i.next, %n
  br i1 %c, label %exit, label %body
exit:
  ret void
}

; In the object file, `one' is two instructions long and `loop' starts at the
; next 16-byte boundary, the gap filled with a nop and a unop.  Its loop
; header is aligned to 16 bytes too.
; OBJ-LABEL: <one>:
; OBJ-NEXT:     0: {{.*}} addq
; OBJ-NEXT:     4: {{.*}} ret
; OBJ-NEXT:     8: {{.*}} nop
; OBJ-NEXT:     c: {{.*}} ldq_u $31, 0($30)
; OBJ-EMPTY:
; OBJ-NEXT:  0000000000000010 <loop>:
; OBJ:         20: {{.*}} stq
; OBJ:         {{[0-9a-f]+}}: {{.*}} beq $1, 0x20
