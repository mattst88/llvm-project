; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mattr=+soft-float -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=SOFT

; An aligned copy goes through the FP registers a doubleword at a time, and a
; struct of a hundred bytes does not reach libc.

declare void @llvm.memcpy.p0.p0.i32(ptr, ptr, i32, i1)

define void @copy_aligned(ptr align 8 %d, ptr align 8 %s) {
; CHECK-LABEL: copy_aligned:
; CHECK-NOT:   memcpy
; CHECK:       fldds
; CHECK:       fstds
; CHECK-NOT:   memcpy
; SOFT-LABEL:  copy_aligned:
; SOFT-NOT:    fldds
; SOFT:        ldw
  call void @llvm.memcpy.p0.p0.i32(ptr align 8 %d, ptr align 8 %s, i32 96, i1 false)
  ret void
}

define void @copy_word_aligned(ptr align 4 %d, ptr align 4 %s) {
; CHECK-LABEL: copy_word_aligned:
; CHECK-NOT:   memcpy
; CHECK-NOT:   fldds
; CHECK:       ldw
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %d, ptr align 4 %s, i32 48, i1 false)
  ret void
}

; Past the limit it is a call.
define void @copy_long(ptr align 8 %d, ptr align 8 %s) {
; CHECK-LABEL: copy_long:
; CHECK:       memcpy
  call void @llvm.memcpy.p0.p0.i32(ptr align 8 %d, ptr align 8 %s, i32 512, i1 false)
  ret void
}
