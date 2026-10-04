; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; A call's delay slot runs before the callee does, so it may set what the
; callee reads: an argument, the linkage register, or (reading %sp) the wide
; argument pointer.  gcc fills call slots the same way.  The call no longer
; reads what its slot sets, or the verifier would see a use ahead of its def.

declare void @ext32(i32)

; CHECK-LABEL: two:
; CHECK:         copy %r19, [[R:%r[0-9]+]]
; CHECK-NEXT:    bl ext32, %r2
; CHECK-NEXT:    ldo 5(%r0), %r26
; CHECK-NEXT:    copy [[R]], %r19
; CHECK-NEXT:    bl ext32, %r2
; CHECK-NEXT:    copy {{%r[0-9]+}}, %r26
;
; WIDE-LABEL: two:
; WIDE:         b,l ext32, %r2
; WIDE-NEXT:    ldo 5(%r0), %r26
; WIDE:         b,l ext32, %r2
; WIDE-NEXT:    ldo -48(%r30), %r29
define void @two(i32 %a) {
  call void @ext32(i32 5)
  call void @ext32(i32 %a)
  ret void
}
