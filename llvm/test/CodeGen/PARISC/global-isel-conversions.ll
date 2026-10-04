; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; fcnvxf and fcnvfxt take their integer in a floating-point register, and there
; is no move between the register files, so it goes through a stack slot.
; Narrow, a doubleword integer is converted out of line, and the slot is at
; -16(%sp), as gcc's is, and needs no frame.

; CHECK-LABEL: si32_f32:
; NARROW:        stw %r26, -16(%r30)
; NARROW-NEXT:   fldws -16(%r30), %fr4L
; NARROW-NEXT:   bv %r0(%r2)
; NARROW-NEXT:   fcnvxf,sgl,sgl %fr4L, %fr4L
; WIDE:          stw %r26, -[[#O:]](%r30)
; WIDE-NEXT:     fldw -[[#O]](%r30), %fr4L
; WIDE-NEXT:     fcnvxf,sgl,sgl %fr4L, %fr4L
define float @si32_f32(i32 %a) {
  %r = sitofp i32 %a to float
  ret float %r
}

; CHECK-LABEL: si32_f64:
; NARROW:        stw %r26, -16(%r30)
; NARROW-NEXT:   fldws -16(%r30), %fr4L
; NARROW-NEXT:   bv %r0(%r2)
; NARROW-NEXT:   fcnvxf,sgl,dbl %fr4L, %fr4
; WIDE:          stw %r26, -[[#O:]](%r30)
; WIDE-NEXT:     fldw -[[#O]](%r30), %fr4L
; WIDE-NEXT:     fcnvxf,sgl,dbl %fr4L, %fr4
define double @si32_f64(i32 %a) {
  %r = sitofp i32 %a to double
  ret double %r
}

; A halfword widens to a register first, and wide that is a doubleword.
; CHECK-LABEL:  si16_f32:
; NARROW:         extrs %r26, 31, 16, [[V:%r[0-9]+]]
; NARROW-NEXT:    stw [[V]], -16(%r30)
; NARROW-NEXT:    fldws -16(%r30), %fr4L
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fcnvxf,sgl,sgl %fr4L, %fr4L
; WIDE:           extrd,s %r26, 63, 16, [[V:%r[0-9]+]]
; WIDE:           std [[V]], -[[#O:]](%r30)
; WIDE-NEXT:      fldd -[[#O]](%r30), %fr4
; WIDE-NEXT:      fcnvxf,dbl,sgl %fr4, %fr4L
define float @si16_f32(i16 %a) {
  %r = sitofp i16 %a to float
  ret float %r
}

; CHECK-LABEL:  si64_f64:
; NARROW:         bl __floatdidf, %r2
; WIDE:           std %r26, -[[#O:]](%r30)
; WIDE-NEXT:      fldd -[[#O]](%r30), %fr4
; WIDE-NEXT:      fcnvxf,dbl,dbl %fr4, %fr4
define double @si64_f64(i64 %a) {
  %r = sitofp i64 %a to double
  ret double %r
}

; CHECK-LABEL:  si64_f32:
; NARROW:         bl __floatdisf, %r2
; WIDE:           std %r26, -[[#O:]](%r30)
; WIDE-NEXT:      fldd -[[#O]](%r30), %fr4
; WIDE-NEXT:      fcnvxf,dbl,sgl %fr4, %fr4L
define float @si64_f32(i64 %a) {
  %r = sitofp i64 %a to float
  ret float %r
}

; CHECK-LABEL: f32_si32:
; NARROW:        fcnvfxt,sgl,sgl %fr4L, %fr4L
; NARROW-NEXT:   fstws %fr4L, -16(%r30)
; NARROW-NEXT:   bv %r0(%r2)
; NARROW-NEXT:   ldw -16(%r30), %r28
; WIDE:          fcnvfxt,sgl,sgl %fr4L, %fr4L
; WIDE-NEXT:     fstw %fr4L, -[[#O:]](%r30)
; WIDE-NEXT:     ldw -[[#O]](%r30), %r28
define i32 @f32_si32(float %a) {
  %r = fptosi float %a to i32
  ret i32 %r
}

; CHECK-LABEL:  f64_si32:
; NARROW:         fcnvfxt,dbl,sgl %fr5, %fr4L
; NARROW-NEXT:    fstws %fr4L, -16(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    ldw -16(%r30), %r28
; WIDE:           fcnvfxt,dbl,sgl %fr4, %fr4L
; WIDE-NEXT:      fstw %fr4L, -[[#O:]](%r30)
; WIDE-NEXT:      ldw -[[#O]](%r30), %r28
define i32 @f64_si32(double %a) {
  %r = fptosi double %a to i32
  ret i32 %r
}

; CHECK-LABEL:  f64_si8:
; NARROW:         fcnvfxt,dbl,sgl %fr5, %fr4L
; NARROW-NEXT:    fstws %fr4L, -16(%r30)
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    ldw -16(%r30), %r28
; WIDE:           fcnvfxt,dbl,dbl %fr4, %fr4
; WIDE-NEXT:      fstd %fr4, -[[#O:]](%r30)
; WIDE-NEXT:      ldd -[[#O]](%r30), %r28
define i8 @f64_si8(double %a) {
  %r = fptosi double %a to i8
  ret i8 %r
}

; CHECK-LABEL:  f64_si64:
; NARROW:         bl __fixdfdi, %r2
; WIDE:           fcnvfxt,dbl,dbl %fr4, %fr4
; WIDE-NEXT:      fstd %fr4, -[[#O:]](%r30)
; WIDE-NEXT:      ldd -[[#O]](%r30), %r28
define i64 @f64_si64(double %a) {
  %r = fptosi double %a to i64
  ret i64 %r
}

; CHECK-LABEL:  f32_si64:
; NARROW:         bl __fixsfdi, %r2
; WIDE:           fcnvfxt,sgl,dbl %fr4L, %fr4
; WIDE-NEXT:      fstd %fr4, -[[#O:]](%r30)
; WIDE-NEXT:      ldd -[[#O]](%r30), %r28
define i64 @f32_si64(float %a) {
  %r = fptosi float %a to i64
  ret i64 %r
}

; Between the two floating-point formats, fcnvff converts in place.
; CHECK-LABEL:  f32_f64:
; CHECK:          fcnvff,sgl,dbl %fr4L, %fr4
define double @f32_f64(float %x) {
  %r = fpext float %x to double
  ret double %r
}

; CHECK-LABEL:  f64_f32:
; NARROW:         fcnvff,dbl,sgl %fr5, %fr4L
; WIDE:           fcnvff,dbl,sgl %fr4, %fr4L
define float @f64_f32(double %x) {
  %r = fptrunc double %x to float
  ret float %r
}
