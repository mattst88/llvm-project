; RUN: llc -mtriple=alpha-unknown-linux-gnu -o /dev/null \
; RUN:   -print-after=alpha-expand-atomic-pseudo < %s 2>&1 | FileCheck %s

; Registers that only the code after the retry loop uses are live through the
; loop, so its block has to list them.

; CHECK:       # Machine code for function add:
; CHECK:       {{^}}bb.1
; CHECK:       liveins: $r16, $r17, $r18, $r19
; CHECK-NEXT:  {{.*}}LDQ_L
define i64 @add(ptr %p, i64 %v, i64 %a, i64 %b) {
  %r = atomicrmw add ptr %p, i64 %v monotonic
  %x = xor i64 %r, %a
  %s = add i64 %x, %b
  ret i64 %s
}
