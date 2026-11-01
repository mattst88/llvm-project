; RUN: llc < %s -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 | FileCheck %s

; A load and an FP store of one element both take the sum as an indexed
; address, so neither needs an add.
define void @rmw(ptr %p, i32 %i, double %x) {
; CHECK-LABEL: rmw:
; CHECK-NOT: sh3add
; CHECK: flddx,s %r25(%r26), %fr{{[0-9]+}}
; CHECK-NOT: sh3add
; CHECK: fstdx,s %fr{{[0-9]+}}, %r25(%r26)
  %q = getelementptr double, ptr %p, i32 %i
  %v = load double, ptr %q
  %a = fadd double %v, %x
  store double %a, ptr %q
  ret void
}

; An integer store has no indexed form, so the sum stays.
define void @rmw_int(ptr %p, i32 %i) {
; CHECK-LABEL: rmw_int:
; CHECK: sh2addl %r25, %r26, [[R:%r[0-9]+]]
; CHECK: stw {{.*}}, 0([[R]])
  %q = getelementptr i32, ptr %p, i32 %i
  %v = load i32, ptr %q
  %a = add i32 %v, 7
  store i32 %a, ptr %q
  ret void
}

; A sum with a displaced user stays too.
define double @displaced(ptr %p, i32 %i) {
; CHECK-LABEL: displaced:
; CHECK: sh3addl
  %q = getelementptr double, ptr %p, i32 %i
  %r = getelementptr double, ptr %q, i32 1
  %v = load double, ptr %q
  %w = load double, ptr %r
  %a = fadd double %v, %w
  ret double %a
}
