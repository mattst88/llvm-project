; RUN: sed -e s/iPTR/i32/g %s | llc -mtriple=hppa-unknown-linux-gnu \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: sed -e s/iPTR/i32/g %s | llc -mtriple=hppa-unknown-linux-gnu -O0 \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: sed -e s/iPTR/i64/g %s | llc -mtriple=hppa64-unknown-linux-gnu \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: sed -e s/iPTR/i64/g %s | llc -mtriple=hppa64-unknown-linux-gnu -O0 \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE

; llvm.get.dynamic.area.offset is where a dynamic allocation starts relative to
; SP: below the outgoing-call area, rounded up to the stack alignment (narrow:
; 48 -> 64; wide: 112 -> 128).  ASan adds it to a saved SP to find the allocas
; a stackrestore frees.

declare iPTR @llvm.get.dynamic.area.offset.iPTR()
declare void @use(ptr)

define iPTR @with_alloca(iPTR %n) {
; CHECK-LABEL: with_alloca:
; NARROW:      ldo -64({{%r([0-9]|[12][0-9])}}), %r28
; WIDE:        ldo -128({{%r([0-9]|[12][0-9])}}), %r28
  %p = alloca i8, iPTR %n
  call void @use(ptr %p)
  %o = call iPTR @llvm.get.dynamic.area.offset.iPTR()
  ret iPTR %o
}

; No variable-sized object: the offset is still the call area's size.
define iPTR @without_alloca() {
; CHECK-LABEL: without_alloca:
; NARROW:      ldo -64({{%r([0-9]|[12][0-9])}}), %r28
; WIDE:        ldo -128({{%r([0-9]|[12][0-9])}}), %r28
  call void @use(ptr null)
  %o = call iPTR @llvm.get.dynamic.area.offset.iPTR()
  ret iPTR %o
}
