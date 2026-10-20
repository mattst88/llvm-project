; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -O2 < %s | FileCheck %s

; A byte or word load zero-extends (ldbu, ldwu), so a value loaded in one
; block and zero-extended in another is exported zero-extended and the using
; block does not extend it again.  zstd's sequence decoder loads its three
; FSE states' fields at the top of the loop and uses them further down.

; CHECK-LABEL: w:
; CHECK-DAG:   ldwu [[W:\$[0-9]+]], 0($16)
; CHECK-DAG:   ldbu [[B:\$[0-9]+]], 2($16)
; CHECK-NOT:   zapnot
; CHECK:       addq [[W]], [[B]], $0
; CHECK:       ret
define i64 @w(ptr %p, ptr %q, i64 %n) {
entry:
  %v = load i16, ptr %p
  %pb = getelementptr i8, ptr %p, i64 2
  %b = load i8, ptr %pb
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %i1, %loop ]
  %s = getelementptr i64, ptr %q, i64 %i
  store i64 %i, ptr %s
  %i1 = add i64 %i, 1
  %c = icmp ult i64 %i1, %n
  br i1 %c, label %loop, label %exit
exit:
  %z = zext i16 %v to i64
  %zb = zext i8 %b to i64
  %r = add i64 %z, %zb
  ret i64 %r
}
