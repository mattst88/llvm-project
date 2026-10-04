; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; A wide doubleword is one ldd/std for an integer and one fldd/fstd for a
; double.  Narrow, a double is still one fldd/fstd, but an integer splits into
; words, as does a double that only moves from memory to memory.  Aligned to
; only a word, a doubleword splits into two words with the high one at the
; lower address.

; CHECK-LABEL:  ldi:
; NARROW-DAG:     ldw 4(%r26), %r29
; NARROW-DAG:     ldw 0(%r26), %r28
; WIDE:           ldd 0(%r26), %r28
define i64 @ldi(ptr %p) {
  %v = load i64, ptr %p
  ret i64 %v
}

; CHECK-LABEL:  sti:
; NARROW-DAG:     stw %r24, 4(%r26)
; NARROW-DAG:     stw %r23, 0(%r26)
; WIDE:           std %r25, 0(%r26)
define void @sti(ptr %p, i64 %v) {
  store i64 %v, ptr %p
  ret void
}

; CHECK-LABEL: ldf:
; CHECK:         fldds 0(%r26), %fr4
define double @ldf(ptr %p) {
  %v = load double, ptr %p
  ret double %v
}

; CHECK-LABEL:  stf:
; NARROW:         fstds %fr7, 0(%r26)
; WIDE:           fstds %fr5, 0(%r26)
define void @stf(ptr %p, double %v) {
  store double %v, ptr %p
  ret void
}

; CHECK-LABEL:  ldf_add:
; CHECK:          fldds 0(%r26), [[V:%fr[0-9]+]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fadd,dbl [[V]], %fr7, %fr4
; WIDE-NEXT:      bve (%r2)
; WIDE-NEXT:      fadd,dbl [[V]], %fr5, %fr4
define double @ldf_add(ptr %p, double %x) {
  %v = load double, ptr %p
  %s = fadd double %v, %x
  ret double %s
}

; A double copied through a general register pair is still copied whole.
; CHECK-LABEL:  cpyf:
; NARROW-DAG:     ldw 0(%r26), [[HI:%r[0-9]+]]
; NARROW-DAG:     ldw 4(%r26), [[LO:%r[0-9]+]]
; NARROW-DAG:     stw [[HI]], 0(%r25)
; NARROW-DAG:     stw [[LO]], 4(%r25)
; WIDE:           ldd 0(%r26), [[V:%r[0-9]+]]
; WIDE:           std [[V]], 0(%r25)
define void @cpyf(ptr %p, ptr %q) {
  %v = load double, ptr %p
  store double %v, ptr %q
  ret void
}

; A load that both feeds an fadd and is stored stays whole for the store too.
; CHECK-LABEL: ldf_both:
; CHECK:         fldds 0(%r26), [[V:%fr[0-9]+]]
; CHECK-NEXT:    fstds [[V]], 0(%r25)
; CHECK-NEXT:    fadd,dbl [[V]], [[V]], [[S:%fr[0-9]+]]
; CHECK-NEXT:    {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:    fstds [[S]], 0(%r24)
define void @ldf_both(ptr %p, ptr %q, ptr %r) {
  %v = load double, ptr %p
  store double %v, ptr %q
  %s = fadd double %v, %v
  store double %s, ptr %r
  ret void
}

; CHECK-LABEL:  ldi_a4:
; NARROW-DAG:     ldw 4(%r26), %r29
; NARROW-DAG:     ldw 0(%r26), %r28
; WIDE-DAG:       ldw 0(%r26), [[HI:%r[0-9]+]]
; WIDE-DAG:       ldw 4(%r26), [[LO:%r[0-9]+]]
; WIDE:           depd,z [[HI]], 31, 32, [[HS:%r[0-9]+]]
; WIDE-NEXT:      bve (%r2)
; WIDE-NEXT:      or [[HS]], [[LO]], %r28
define i64 @ldi_a4(ptr %p) {
  %v = load i64, ptr %p, align 4
  ret i64 %v
}

; CHECK-LABEL:  sti_a4:
; NARROW-DAG:     stw %r24, 4(%r26)
; NARROW-DAG:     stw %r23, 0(%r26)
; WIDE-DAG:       extrd,u %r25, 31, 32, [[HI:%r[0-9]+]]
; WIDE-DAG:       stw [[HI]], 0(%r26)
; WIDE-DAG:       stw %r25, 4(%r26)
define void @sti_a4(ptr %p, i64 %v) {
  store i64 %v, ptr %p, align 4
  ret void
}
