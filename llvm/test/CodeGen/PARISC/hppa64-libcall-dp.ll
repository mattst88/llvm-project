; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; A module-built call is routed by the loader through an import stub that reads
; %dp to find the module's linkage table and leaves the callee's %dp behind, so
; the caller keeps its own in a callee-saved register and copies it back after
; any call that is followed by a read of %dp, whether that read is an access
; to the linkage table or another call, as gcc does.  That has to happen for a
; call the compiler invents as much as for a call in the source:
; the wide ABI has no integer divide, so `a / b` becomes a call to __divdi3,
; and a second call after an unrestored one indexes the wrong table.
;
; It used not to happen, because the restore was appended to the chain
; LowerCall returns and expanding a libcall keeps only the call's value,
; re-rooting the chain from the call itself and dropping the restore.  The
; restores now sit inside the call sequence, which every consumer keeps.

define i64 @two_libcalls(i64 %a, i64 %b) {
; CHECK-LABEL: two_libcalls:
; CHECK:         copy %r27, %r[[SAVE:[0-9]+]]
; CHECK-NEXT:    b,l __divdi3, %r2
; CHECK-NEXT:    ldo -48(%r30), %r29
; CHECK-NEXT:    copy %r[[SAVE]], %r27
; CHECK:         b,l __divdi3, %r2
; CHECK-NOT:     %r27
; CHECK:         bve (%r2)
  %m = sdiv i64 %a, %b
  %n = sdiv i64 %m, %a
  ret i64 %n
}

declare void @ext(i64)

; An ordinary call that nothing follows needs neither the copy nor the restore.
define void @ordinary(i64 %a) {
; CHECK-LABEL: ordinary:
; CHECK-NOT:     %r27
; CHECK:         b,l ext, %r2
; CHECK-NOT:     %r27
; CHECK:         bve (%r2)
  call void @ext(i64 %a)
  ret void
}
