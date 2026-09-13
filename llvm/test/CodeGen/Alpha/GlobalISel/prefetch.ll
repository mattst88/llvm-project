; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev5 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=EV5

; A prefetch is a load to R31 or F31, the read/write and locality hints picking
; which of four, and a constant offset folds into its displacement.  The
; legalizer had no rule for G_PREFETCH, so every function with one fell back.

define void @hints(ptr %p) {
; CHECK-LABEL: hints:
; CHECK:      ldah $0, 1($31)
; CHECK-NEXT: ldl $31, 0($16)
; CHECK-NEXT: addq $16, $0, $0
; CHECK-NEXT: lds $f31, 0($16)
; CHECK-NEXT: ldq $31, 0($16)
; CHECK-NEXT: ldt $f31, 0($16)
; CHECK-NEXT: ldl $31, 256($16)
; CHECK-NEXT: lds $f31, 0($0)
; CHECK-NEXT: ret
  call void @llvm.prefetch.p0(ptr %p, i32 0, i32 3, i32 1)
  call void @llvm.prefetch.p0(ptr %p, i32 1, i32 3, i32 1)
  call void @llvm.prefetch.p0(ptr %p, i32 0, i32 0, i32 1)
  call void @llvm.prefetch.p0(ptr %p, i32 1, i32 0, i32 1)
  %q = getelementptr i8, ptr %p, i64 256
  call void @llvm.prefetch.p0(ptr %q, i32 0, i32 3, i32 1)
  %r = getelementptr i8, ptr %p, i64 65536
  call void @llvm.prefetch.p0(ptr %r, i32 1, i32 2, i32 0)
  ret void
}

; Before the 21264 a load to R31 is an ordinary load that can fault, so the
; prefetch is dropped, and the address computed for it with it.
; EV5-LABEL: hints:
; EV5-NOT:   ld
; EV5-NOT:   addq
; EV5:       ret

declare void @llvm.prefetch.p0(ptr, i32, i32, i32)
