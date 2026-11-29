; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -O2 < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -O2 \
; RUN:   -parisc-enable-hoist-dispatch-table=false < %s | FileCheck %s --check-prefix=OFF

; A computed-goto interpreter: SimplifyCFG has merged every handler's goto into
; one indirectgoto block, which the tail duplicator copies back into each
; handler.  The entry block also branches straight to a handler, so the cycle
; is irreducible and MachineLICM cannot hoist the table's address.  The pass
; takes it once, in the entry block, rather than in every copy.

; CHECK-LABEL: run:
; CHECK:       ldil L%run.targets, [[H:%r[0-9]+]]
; CHECK-NEXT:  ldo R%run.targets([[H]]), [[T:%r[0-9]+]]
; CHECK:       ldwx,s [[R:%r[0-9]+]]([[T]]), [[R]]
; CHECK-NEXT:  bv,n %r0([[R]])
; CHECK:       b,l f, %r2
; CHECK-NOT:   run.targets
; CHECK:       ldwx,s [[R]]([[T]]), [[R]]
; CHECK-NEXT:  bv,n %r0([[R]])
; CHECK-NOT:   run.targets
; CHECK:       .Lfunc_end0:

; OFF-LABEL:   run:
; OFF:         ldil L%run.targets
; OFF:         bv,n %r0(%r{{[0-9]+}})
; OFF:         b,l f, %r2
; OFF:         ldil L%run.targets
; OFF:         bv,n %r0(%r{{[0-9]+}})

@run.targets = internal unnamed_addr constant [4 x ptr] [ptr blockaddress(@run, %op0), ptr blockaddress(@run, %op1), ptr blockaddress(@run, %op2), ptr blockaddress(@run, %op3)], align 4

declare void @f(i32)

define i32 @run(ptr %pc, i32 %acc) {
entry:
  %b0 = load i8, ptr %pc, align 1
  %i0 = zext i8 %b0 to i32
  %resume = icmp eq i32 %acc, 0
  br i1 %resume, label %op1, label %indirectgoto

op0:
  %a0 = add i32 %acc.cur, 1
  tail call void @f(i32 %a0)
  br label %next

op1:
  %acc.op1 = phi i32 [ %acc.cur, %indirectgoto ], [ 1, %entry ]
  %pc.op1 = phi ptr [ %pc.cur, %indirectgoto ], [ %pc, %entry ]
  %a1 = shl i32 %acc.op1, 1
  tail call void @f(i32 %a1)
  br label %next

op2:
  %a2 = xor i32 %acc.cur, 7
  tail call void @f(i32 %a2)
  br label %next

op3:
  ret i32 %acc.cur

next:
  %acc.next = phi i32 [ %a0, %op0 ], [ %a1, %op1 ], [ %a2, %op2 ]
  %pc.prev = phi ptr [ %pc.cur, %op0 ], [ %pc.op1, %op1 ], [ %pc.cur, %op2 ]
  %pc.next = getelementptr inbounds i8, ptr %pc.prev, i32 1
  %b = load i8, ptr %pc.next, align 1
  %i = zext i8 %b to i32
  br label %indirectgoto

indirectgoto:
  %pc.cur = phi ptr [ %pc, %entry ], [ %pc.next, %next ]
  %acc.cur = phi i32 [ %acc, %entry ], [ %acc.next, %next ]
  %idx = phi i32 [ %i0, %entry ], [ %i, %next ]
  %slot = getelementptr [4 x i8], ptr @run.targets, i32 %idx
  %dest = load ptr, ptr %slot, align 4
  indirectbr ptr %dest, [label %op0, label %op1, label %op2, label %op3]
}
