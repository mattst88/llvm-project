; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -O2 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8700 -O2 \
; RUN:   -parisc-mul-batch-limit=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=ONE

; A load of a word just stored waits for the store to retire, so independent
; multiplies run side by side: all the operand stores, then the FP loads, the
; xmpyus, the product stores and the loads.
define void @batch(ptr %p, i32 %a, i32 %b, i32 %c, i32 %d) {
; CHECK-LABEL: batch:
; CHECK-COUNT-3: xmpyu
; CHECK:         fstds
; CHECK-COUNT-2: fstd
; CHECK-NOT:     xmpyu
; CHECK:         bv
;
; ONE-LABEL: batch:
; ONE:         xmpyu
; ONE:         fstd
; ONE:         xmpyu
; ONE:         fstd
; ONE:         xmpyu
; ONE:         fstd
  %x = mul i32 %a, %b
  %y = mul i32 %b, %c
  %z = mul i32 %c, %d
  store i32 %x, ptr %p
  %q = getelementptr i32, ptr %p, i32 1
  store i32 %y, ptr %q
  %r = getelementptr i32, ptr %p, i32 2
  store i32 %z, ptr %r
  ret void
}

; A multiply's slot aliases no IR value, so a store through a pointer between
; two multiplies does not hold them apart.
define void @past_store(ptr noalias %p, ptr noalias %v, i32 %a, i32 %b) {
; CHECK-LABEL: past_store:
; CHECK:         xmpyu
; CHECK-NEXT:    xmpyu
; CHECK:         bv
  %l0 = load i32, ptr %v
  %x = mul i32 %l0, %a
  store i32 %x, ptr %p
  %u = getelementptr i32, ptr %v, i32 1
  %l1 = load i32, ptr %u
  %y = mul i32 %l1, %b
  %q = getelementptr i32, ptr %p, i32 1
  store i32 %y, ptr %q
  ret void
}

; A multiply that uses another's product cannot join its group.
define i32 @dependent(i32 %a, i32 %b, i32 %c) {
; CHECK-LABEL: dependent:
; CHECK:         xmpyu
; CHECK:         ldw
; CHECK:         stw
; CHECK:         xmpyu
  %x = mul i32 %a, %b
  %y = mul i32 %x, %c
  ret i32 %y
}
