; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=STATIC
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=STATIC
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=PIC

; An executable reaches its linkage table through %dp, so %r19 is an ordinary
; caller-saved register there and is neither saved in the frame marker nor
; restored after a call; position-independent code keeps it as the linkage
; table pointer.  %r31, the millicode return pointer, is caller-saved in both.

@ext = external global i32
declare void @f()

; STATIC-LABEL: dlt:
; STATIC:         addil LT'ext, %r27
; PIC-LABEL:    dlt:
; PIC:            addil LT'ext, %r19
define i32 @dlt() {
  %v = load i32, ptr @ext
  ret i32 %v
}

; STATIC-LABEL: calls:
; STATIC-NOT:     %r19
; STATIC:         .Lfunc_end1:
; PIC-LABEL:    calls:
; PIC:            stw %r19, -32(%r30)
; PIC:            bl f, %r2
; PIC:            ldw -{{[0-9]+}}(%r{{[0-9]+}}), %r19
define void @calls() {
  call void @f()
  call void @f()
  ret void
}

; Eleven values live across no call fit in the eleven caller-saved registers
; that include %r19 and %r31, so no callee-saved register is touched.
; STATIC-LABEL: pressure:
; STATIC-NOT:     {{%r([3-9]|1[0-8])([^0-9]|$)}}
; STATIC:         .Lfunc_end2:
define i32 @pressure(ptr %p) {
  %q0 = getelementptr i32, ptr %p, i32 0
  %q1 = getelementptr i32, ptr %p, i32 1
  %q2 = getelementptr i32, ptr %p, i32 2
  %q3 = getelementptr i32, ptr %p, i32 3
  %q4 = getelementptr i32, ptr %p, i32 4
  %q5 = getelementptr i32, ptr %p, i32 5
  %q6 = getelementptr i32, ptr %p, i32 6
  %q7 = getelementptr i32, ptr %p, i32 7
  %q8 = getelementptr i32, ptr %p, i32 8
  %q9 = getelementptr i32, ptr %p, i32 9
  %v0 = load volatile i32, ptr %q0
  %v1 = load volatile i32, ptr %q1
  %v2 = load volatile i32, ptr %q2
  %v3 = load volatile i32, ptr %q3
  %v4 = load volatile i32, ptr %q4
  %v5 = load volatile i32, ptr %q5
  %v6 = load volatile i32, ptr %q6
  %v7 = load volatile i32, ptr %q7
  %v8 = load volatile i32, ptr %q8
  %v9 = load volatile i32, ptr %q9
  store volatile i32 %v0, ptr %q9
  store volatile i32 %v1, ptr %q8
  store volatile i32 %v2, ptr %q7
  store volatile i32 %v3, ptr %q6
  store volatile i32 %v4, ptr %q5
  store volatile i32 %v5, ptr %q4
  store volatile i32 %v6, ptr %q3
  store volatile i32 %v7, ptr %q2
  store volatile i32 %v8, ptr %q1
  store volatile i32 %v9, ptr %q0
  ret i32 0
}
