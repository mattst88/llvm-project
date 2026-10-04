; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -verify-machineinstrs -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 -verify-machineinstrs -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s --check-prefix=WIDE

; The setjmp lowering stores the frame address in the jump buffer, so it reads
; the frame register, which nothing defines until the prologue is inserted
; after register allocation.  Reading an undefined register is only safe
; because the register is reserved -- LiveIntervals tracks the definitions of
; a reserved register and never its uses.
;
; A register unit counts as reserved only when every super-register of its
; roots is reserved, and the GPRs pair into GR64 tuples: %r3 is the sub_hi of
; %r3:%r4.  Reserving %r3 alone left its unit unreserved, LiveIntervals
; extended the unit to uses, and the result failed the machine verifier with
; "Live segment doesn't end at a valid instruction" -- the segment ended at a
; copy the register coalescer had removed.

@buf = global [5 x ptr] zeroinitializer

declare void @baz()
declare i32 @llvm.eh.sjlj.setjmp(ptr)

define i32 @sj() nounwind {
; CHECK-LABEL: sj:
; The frame pointer is set up and handed to the buffer.
; CHECK: stw %r3,
; WIDE: std %r3,
entry:
  %r = call i32 @llvm.eh.sjlj.setjmp(ptr @buf)
  %c = icmp eq i32 %r, 0
  br i1 %c, label %out, label %land

land:
  call void @baz()
  br label %out

out:
  ret i32 %r
}
