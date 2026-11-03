; A call to a function of this module, which no linker stub can come between,
; returns with %r19 (the linkage-table pointer) as it was, and so does
; millicode: neither is followed by a restore of %r19, and a function whose
; calls are all such saves none.  A call that may reach another module, through
; a stub or through a tail call of its callee, is.
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -relocation-model=pic \
; RUN:   -parisc-local-call-keeps-r19=false < %s | FileCheck %s --check-prefix=OFF

declare void @ext(i32)
declare void @extmust(i32)

define internal void @loc(i32 %a) noinline {
  call void @ext(i32 %a)
  ret void
}

define internal void @musttailext(i32 %a) noinline {
  musttail call void @extmust(i32 %a)
  ret void
}

; Its tail call goes to a function of this module, which keeps %r19.
define internal void @tailloc(i32 %a) noinline {
  tail call void @loc(i32 %a)
  ret void
}

; CHECK-LABEL: local:
; CHECK-NOT:     %r19
; CHECK:         {{b,l|bl}} loc, %r2
; CHECK-NOT:     %r19
; CHECK:         {{b,l|bl}} tailloc, %r2
; CHECK-NOT:     %r19
; CHECK:         .size local
; OFF-LABEL:   local:
; OFF:           stw %r19, -32(%r30)
; OFF:           {{b,l|bl}} loc, %r2
; OFF:           %r19
define void @local(i32 %a) {
  call void @loc(i32 %a)
  call void @tailloc(i32 %a)
  ret void
}

; CHECK-LABEL: external:
; CHECK:         stw %r19, -32(%r30)
; CHECK:         {{b,l|bl}} ext, %r2
; CHECK:         ldw -96(%r30), %r19
; CHECK:         {{b,l|bl}} musttailext, %r2
; CHECK:         ldw -96(%r30), %r19
define void @external(i32 %a) {
  call void @ext(i32 %a)
  call void @musttailext(i32 %a)
  call void @loc(i32 %a)
  ret void
}

; CHECK-LABEL: milli:
; CHECK-NOT:     %r19
; CHECK:         $$remI
; CHECK-NOT:     %r19
; CHECK:         .size milli
define i32 @milli(i32 %a, i32 %b) {
  %r = srem i32 %a, %b
  ret i32 %r
}

; A preemptible definition may be another module's at run time.
; CHECK-LABEL: preempt:
; CHECK:         stw %r19, -32(%r30)
; CHECK:         ldw -96(%r30), %r19
define void @preemptible(i32 %a) noinline {
  ret void
}
define void @preempt(i32 %a) {
  call void @preemptible(i32 %a)
  call void @ext(i32 0)
  ret void
}
