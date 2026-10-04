; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; The stack grows upward, so %sp moves up by the size, rounded to the 64-byte
; stack alignment.  The block starts below the frame marker and argument words
; the call to @use writes just below %sp, as on the SelectionDAG path.
; (The wide ABI is not tested: GlobalISel cannot lower its calls yet.)

; CHECK-LABEL:  dyn:
; CHECK:          ldo 63(%r26), [[S:%r[0-9]+]]
; CHECK-NEXT:     ldo -64(%r0), [[M:%r[0-9]+]]
; CHECK-NEXT:     and [[S]], [[M]], [[SIZE:%r[0-9]+]]
; CHECK-NEXT:     copy %r30, [[OLD:%r[0-9]+]]
; CHECK-NEXT:     add,l [[OLD]], [[SIZE]], %r30
; CHECK:          bl use, %r2
; CHECK-NEXT:     ldo -64([[OLD]]), %r26
define void @dyn(i32 %n) {
  %p = alloca i8, i32 %n, align 8
  call void @use(ptr %p)
  ret void
}

; A block aligned beyond the stack's starts at the usual place rounded up, and
; %sp moves up by the difference as well, as on the SelectionDAG path
; (alloca-dynamic-overaligned.ll).
; CHECK-LABEL:  dyn128:
; CHECK:          ldo 64(%r0), [[EXTRA:%r[0-9]+]]
; CHECK-NEXT:     add,l [[SZ:%r[0-9]+]], [[EXTRA]], [[SIZE:%r[0-9]+]]
; CHECK-NEXT:     copy %r30, [[OLD:%r[0-9]+]]
; CHECK-NEXT:     add,l [[OLD]], [[SIZE]], %r30
; CHECK-NEXT:     ldo -64([[OLD]]), [[A:%r[0-9]+]]
; CHECK-NEXT:     ldo 127(%r0), [[C127:%r[0-9]+]]
; CHECK-NEXT:     add,l [[A]], [[C127]], [[A1:%r[0-9]+]]
; CHECK-NEXT:     ldo -128(%r0), [[M:%r[0-9]+]]
; CHECK:          bl use, %r2
; CHECK-NEXT:     and [[A1]], [[M]], %r26
define void @dyn128(i32 %n) {
  %p = alloca i8, i32 %n, align 128
  call void @use(ptr %p)
  ret void
}

declare void @use(ptr)
