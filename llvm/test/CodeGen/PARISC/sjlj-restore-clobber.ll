; RUN: llc -mtriple=hppa-unknown-linux-gnu -stop-after=finalize-isel < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -stop-after=finalize-isel < %s | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -stop-after=finalize-isel -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -stop-after=finalize-isel -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s --check-prefix=WIDE

; A longjmp resumes in the restore block with only SP and FP recovered, so
; nothing a register held survives.  That has to be said twice: once where the
; setjmp is taken, for values live across it, and once at the point of
; re-entry, for definitions an optimization later sinks past the setjmp -- a
; value defined after the setup and used after the join has to reach the join
; on the longjmp path too.

declare i32 @llvm.eh.sjlj.setjmp(ptr)

define i32 @sj(ptr %buf) {
  %r = call i32 @llvm.eh.sjlj.setjmp(ptr %buf)
  ret i32 %r
}

; The setjmp point, which also terminates its block: the branch to the block a
; returning longjmp resumes at is real, and a block with two successors and no
; terminator is a shape the rest of CodeGen does not expect.
; CHECK:      STW
; CHECK-NEXT: EH_SJLJ_SETUP %bb.[[RESUME:[0-9]+]], csr_parisc_noregs
; WIDE:       STD
; WIDE-NEXT:  EH_SJLJ_SETUP %bb.[[RESUME:[0-9]+]], csr_parisc_noregs

; ... and the block longjmp branches back to, where the same clobber is stated
; again.  That one opens its block, so it must not be a terminator.
; CHECK:      bb.[[RESUME]] {{.*}}machine-block-address-taken
; CHECK:        EH_SJLJ_CLOBBER csr_parisc_noregs
; WIDE:       bb.[[RESUME]] {{.*}}machine-block-address-taken
; WIDE:         EH_SJLJ_CLOBBER csr_parisc_noregs
