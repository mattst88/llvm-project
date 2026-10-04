; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -O1 \
; RUN:   -verify-machineinstrs -stop-after=finalize-isel < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -O1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=ASM
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic -O1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=ASM

; A landing pad's restore of the linkage register goes after its PHIs and its
; EH label: a pad reached from two invokes merges the flag below with a PHI,
; and a copy ahead of it is not a function the verifier accepts.

declare void @g()
declare void @h()
declare i32 @__gxx_personality_v0(...)

; CHECK-LABEL: name: two_invokes
; CHECK:       bb.2.lpad (landing-pad):
; CHECK:         {{^ *}}%{{[0-9]+}}:gprc = PHI
; CHECK-NEXT:    EH_LABEL
; CHECK-NEXT:    $r19 = COPY

; ASM-LABEL: two_invokes:
define void @two_invokes() personality ptr @__gxx_personality_v0 {
entry:
  invoke void @g()
          to label %cont unwind label %lpad

cont:
  invoke void @g()
          to label %done unwind label %lpad

lpad:
  %first = phi i1 [ true, %entry ], [ false, %cont ]
  %lp = landingpad { ptr, i32 }
          cleanup
  br i1 %first, label %cleanup, label %done

cleanup:
  call void @h()
  ret void

done:
  ret void
}
