; On PA2.0 a tail call, a bl reaching +-256KB, goes only to a function this
; module defines: a function of another object may need a linker stub, where
; an ordinary call is a b,l reaching +-8MB.  PA1.1's calls are bl as well.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -global-isel \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -parisc-tail-call-external < %s | FileCheck %s --check-prefix=EXT
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=EXT

declare i32 @ext(i32)

define i32 @local(i32 %x) noinline {
  %r = add i32 %x, 3
  ret i32 %r
}

define i32 @to_ext(i32 %x) {
; CHECK-LABEL: to_ext:
; CHECK:         b,l ext, %r2
; CHECK:         bv %r0(%r2)
; EXT-LABEL:   to_ext:
; EXT:           bl ext, %r0
  %r = tail call i32 @ext(i32 %x)
  ret i32 %r
}

define i32 @to_local(i32 %x) {
; CHECK-LABEL: to_local:
; CHECK:         bl local, %r0
; EXT-LABEL:   to_local:
; EXT:           bl local, %r0
  %r = tail call i32 @local(i32 %x)
  ret i32 %r
}

define void @to_memset(ptr %p, i32 %n) {
; CHECK-LABEL: to_memset:
; CHECK:         b,l memset, %r2
; EXT-LABEL:   to_memset:
; EXT:           bl memset, %r0
  tail call void @llvm.memset.p0.i32(ptr %p, i8 0, i32 %n, i1 false)
  ret void
}

define i32 @must(i32 %x) {
; CHECK-LABEL: must:
; CHECK:         bl ext, %r0
  %r = musttail call i32 @ext(i32 %x)
  ret i32 %r
}
