; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 \
; RUN:   -stop-after=alpha-split-early-return < %s | FileCheck %s --check-prefix=IR

; A recursive walk that returns at once on a null node: the shared return
; block's PHI gets the callee-saved register of the long path's result, so
; the early exit would write a callee-saved register and shrink-wrapping would
; keep the frame in the entry block.  With a return of its own the null test
; comes before the prologue, as gcc's ipa-split arranges.

; CHECK-LABEL: walk:
; CHECK:       ldgp $29, 0($27)
; CHECK-NEXT:  beq $16, [[EARLY:.LBB[0-9_]+]]
; CHECK-NEXT:  # %bb.1:
; CHECK-NEXT:  lda $30, -{{[0-9]+}}($30)
; CHECK:       [[EARLY]]:
; CHECK-NEXT:  lda $0, 0($31)
; CHECK-NEXT:  ret

; IR-LABEL: define ptr @walk(
; IR:         br i1 %null, label %done.early, label %body
; IR:       done.early:
; IR-NEXT:    call void @llvm.lifetime.end.p0(ptr %buf)
; IR-NEXT:    ret ptr null
; IR:       done:
; IR-NEXT:    %r = phi ptr [ %c, %body ]
declare ptr @visit(ptr, ptr)
define ptr @walk(ptr %n) {
entry:
  %buf = alloca [4 x ptr]
  call void @llvm.lifetime.start.p0(ptr %buf)
  %null = icmp eq ptr %n, null
  br i1 %null, label %done, label %body

body:
  %l = load ptr, ptr %n
  %a = call ptr @walk(ptr %l)
  store ptr %a, ptr %buf
  %c = call ptr @visit(ptr %n, ptr %buf)
  br label %done

done:
  %r = phi ptr [ null, %entry ], [ %c, %body ]
  call void @llvm.lifetime.end.p0(ptr %buf)
  ret ptr %r
}

; A function without calls may need no frame, so its return stays shared.
; IR-LABEL: define i64 @leaf(
; IR-NOT:     .early
; IR:         ret i64
define i64 @leaf(ptr %p, i64 %n) {
entry:
  %z = icmp eq i64 %n, 0
  br i1 %z, label %done, label %body

body:
  %v = load i64, ptr %p
  %m = mul i64 %v, %n
  br label %done

done:
  %r = phi i64 [ 0, %entry ], [ %m, %body ]
  ret i64 %r
}

; Nor does a return block that does more than return.
; IR-LABEL: define i64 @busy(
; IR-NOT:     .early
; IR:         ret i64
declare i64 @g(i64)
define i64 @busy(i64 %n) {
entry:
  %z = icmp eq i64 %n, 0
  br i1 %z, label %done, label %body

body:
  %c = call i64 @g(i64 %n)
  br label %done

done:
  %r = phi i64 [ 0, %entry ], [ %c, %body ]
  %s = add i64 %r, 1
  ret i64 %s
}
