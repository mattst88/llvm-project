; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8900 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8900 -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=GISEL
; RUN: llc -mtriple=hppa1.1-unknown-linux-gnu < %s | FileCheck %s --check-prefix=NOPF
; RUN: llc -mtriple=hppa1.1-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s --check-prefix=NOPF
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s --check-prefix=NOPF

; Neither PA1.1 nor the wide ABI has a prefetch (the NOPF runs).

declare void @llvm.prefetch.p0(ptr, i32, i32, i32)

; A load to %r0 is a prefetch, for a read and for a write alike.
; CHECK-LABEL: read:
; CHECK: ldw 64(%r26), %r0
; GlobalISel does not fold the offset into the load.
; GISEL-LABEL: read:
; GISEL: ldo 64(%r26), [[P:%r[0-9]+]]
; GISEL: ldw 0([[P]]), %r0
; NOPF-LABEL: read:
; NOPF-NOT: ldw
; NOPF: bv
define void @read(ptr %p) {
  %q = getelementptr i8, ptr %p, i32 64
  call void @llvm.prefetch.p0(ptr %q, i32 0, i32 3, i32 1)
  ret void
}

; CHECK-LABEL: write:
; CHECK: ldw 0(%r26), %r0
; GISEL-LABEL: write:
; GISEL: ldw 0(%r26), %r0
define void @write(ptr %p) {
  call void @llvm.prefetch.p0(ptr %p, i32 1, i32 3, i32 1)
  ret void
}

; An instruction prefetch has no form here.
; CHECK-LABEL: code:
; CHECK-NOT: ldw
; CHECK: bv
; GISEL-LABEL: code:
; GISEL-NOT: ldw
; GISEL: bv
; NOPF-LABEL: code:
; NOPF-NOT: ldw
; NOPF: b
define void @code(ptr %p) {
  call void @llvm.prefetch.p0(ptr %p, i32 0, i32 3, i32 0)
  ret void
}
