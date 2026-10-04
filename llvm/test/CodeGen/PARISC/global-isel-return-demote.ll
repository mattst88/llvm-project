; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A return value the return registers cannot hold is written through a
; hidden pointer the caller passes in %r28, as gcc does.

; CHECK-LABEL:  i128_slot2:
; CHECK-DAG:      ldw -56(%r30), {{%r[0-9]+}}
; CHECK-DAG:      ldw -52(%r30), {{%r[0-9]+}}
; CHECK-DAG:      stw {{%r[0-9]+}}, 12(%r28)
; CHECK-DAG:      stw %r24, 0(%r28)
; CHECK-DAG:      bv %r0(%r2)
define i128 @i128_slot2(i64 %x, i128 %a) {
  ret i128 %a
}

; The caller keeps its own sret pointer, passes a buffer in its frame, and
; copies the result out of that buffer after the call.
; CHECK-LABEL:  call128:
; CHECK:          copy %r28, [[OUT:%r[0-9]+]]
; CHECK-DAG:      ldo 1(%r0), %r26
; CHECK-DAG:      ldo -[[BUF:[0-9]+]](%r30), %r28
; CHECK-DAG:      bl g128, %r2
; CHECK:          ldw -[[BUF]](%r30), [[W0:%r[0-9]+]]
; CHECK:          stw [[W0]], 0([[OUT]])
define i128 @call128() {
  %r = call i128 @g128(i32 1)
  ret i128 %r
}

declare i128 @g128(i32)
