; A prefetch with modify intent writes nothing, but llvm.prefetch with rw=1 is
; given a store memory operand.  A store to an address that alias analysis
; cannot follow (the prefetch's is rounded down to its line) is ordered against
; every load around it, so the machine scheduler kept a daxpy loop's loads of
; x behind the prefetch of y.  The prefetch is selected with a load operand
; instead, on both instruction selectors.
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -verify-machineinstrs \
; RUN:   -stop-after=finalize-isel < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs \
; RUN:   -stop-after=instruction-select < %s | FileCheck %s

declare void @llvm.prefetch(ptr, i32, i32, i32)

define void @write_prefetches(ptr %p) {
; CHECK-LABEL: name: write_prefetches
; CHECK: PREFW {{.*}} :: (load {{.*}}from %ir.p{{[,)]}}
; CHECK: PREFWEN {{.*}} :: (load {{.*}}from %ir.p{{[,)]}}
; CHECK: PREFR {{.*}} :: (load {{.*}}from %ir.p{{[,)]}}
  call void @llvm.prefetch(ptr %p, i32 1, i32 3, i32 1)
  call void @llvm.prefetch(ptr %p, i32 1, i32 0, i32 1)
  call void @llvm.prefetch(ptr %p, i32 0, i32 3, i32 1)
  ret void
}
