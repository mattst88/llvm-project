; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; fcmp sets the C bit and ftest nullifies the ldo that would clear the answer.
; There is no condition for unordered-or-equal or its opposite, so those are one
; minus the other sense.

; CHECK-LABEL:  oeq_float:
; CHECK:          fcmp,sgl,= %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @oeq_float(float %a, float %b) {
  %c = fcmp oeq float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ogt_float:
; CHECK:          fcmp,sgl,> %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ogt_float(float %a, float %b) {
  %c = fcmp ogt float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  oge_float:
; CHECK:          fcmp,sgl,>= %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @oge_float(float %a, float %b) {
  %c = fcmp oge float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  olt_float:
; CHECK:          fcmp,sgl,< %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @olt_float(float %a, float %b) {
  %c = fcmp olt float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ole_float:
; CHECK:          fcmp,sgl,<= %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ole_float(float %a, float %b) {
  %c = fcmp ole float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  one_float:
; CHECK:          fcmp,sgl,<> %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @one_float(float %a, float %b) {
  %c = fcmp one float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ord_float:
; CHECK:          fcmp,sgl,!? %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ord_float(float %a, float %b) {
  %c = fcmp ord float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  uno_float:
; CHECK:          fcmp,sgl,? %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @uno_float(float %a, float %b) {
  %c = fcmp uno float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ugt_float:
; CHECK:          fcmp,sgl,!<= %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ugt_float(float %a, float %b) {
  %c = fcmp ugt float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  uge_float:
; CHECK:          fcmp,sgl,!< %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @uge_float(float %a, float %b) {
  %c = fcmp uge float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ult_float:
; CHECK:          fcmp,sgl,!>= %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ult_float(float %a, float %b) {
  %c = fcmp ult float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ule_float:
; CHECK:          fcmp,sgl,!> %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ule_float(float %a, float %b) {
  %c = fcmp ule float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ueq_float:
; CHECK:          fcmp,sgl,<> %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), [[R:%r[0-9]+]]
; CHECK-NEXT:     {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:     subi 1, [[R]], %r28
define i32 @ueq_float(float %a, float %b) {
  %c = fcmp ueq float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  une_float:
; CHECK:          fcmp,sgl,= %fr4L, %fr5L
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), [[R:%r[0-9]+]]
; CHECK-NEXT:     {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:     subi 1, [[R]], %r28
define i32 @une_float(float %a, float %b) {
  %c = fcmp une float %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  oeq_double:
; NARROW:         fcmp,dbl,= %fr5, %fr7
; WIDE:           fcmp,dbl,= %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @oeq_double(double %a, double %b) {
  %c = fcmp oeq double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ogt_double:
; NARROW:         fcmp,dbl,> %fr5, %fr7
; WIDE:           fcmp,dbl,> %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ogt_double(double %a, double %b) {
  %c = fcmp ogt double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  oge_double:
; NARROW:         fcmp,dbl,>= %fr5, %fr7
; WIDE:           fcmp,dbl,>= %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @oge_double(double %a, double %b) {
  %c = fcmp oge double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  olt_double:
; NARROW:         fcmp,dbl,< %fr5, %fr7
; WIDE:           fcmp,dbl,< %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @olt_double(double %a, double %b) {
  %c = fcmp olt double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ole_double:
; NARROW:         fcmp,dbl,<= %fr5, %fr7
; WIDE:           fcmp,dbl,<= %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ole_double(double %a, double %b) {
  %c = fcmp ole double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  one_double:
; NARROW:         fcmp,dbl,<> %fr5, %fr7
; WIDE:           fcmp,dbl,<> %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @one_double(double %a, double %b) {
  %c = fcmp one double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ord_double:
; NARROW:         fcmp,dbl,!? %fr5, %fr7
; WIDE:           fcmp,dbl,!? %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ord_double(double %a, double %b) {
  %c = fcmp ord double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  uno_double:
; NARROW:         fcmp,dbl,? %fr5, %fr7
; WIDE:           fcmp,dbl,? %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @uno_double(double %a, double %b) {
  %c = fcmp uno double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ugt_double:
; NARROW:         fcmp,dbl,!<= %fr5, %fr7
; WIDE:           fcmp,dbl,!<= %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ugt_double(double %a, double %b) {
  %c = fcmp ugt double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  uge_double:
; NARROW:         fcmp,dbl,!< %fr5, %fr7
; WIDE:           fcmp,dbl,!< %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @uge_double(double %a, double %b) {
  %c = fcmp uge double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ult_double:
; NARROW:         fcmp,dbl,!>= %fr5, %fr7
; WIDE:           fcmp,dbl,!>= %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ult_double(double %a, double %b) {
  %c = fcmp ult double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ule_double:
; NARROW:         fcmp,dbl,!> %fr5, %fr7
; WIDE:           fcmp,dbl,!> %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), %r28
define i32 @ule_double(double %a, double %b) {
  %c = fcmp ule double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  ueq_double:
; NARROW:         fcmp,dbl,<> %fr5, %fr7
; WIDE:           fcmp,dbl,<> %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), [[R:%r[0-9]+]]
; CHECK-NEXT:     {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:     subi 1, [[R]], %r28
define i32 @ueq_double(double %a, double %b) {
  %c = fcmp ueq double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; CHECK-LABEL:  une_double:
; NARROW:         fcmp,dbl,= %fr5, %fr7
; WIDE:           fcmp,dbl,= %fr4, %fr5
; CHECK-NEXT:     ftest
; CHECK-NEXT:     ldo 0(%r0), [[R:%r[0-9]+]]
; CHECK-NEXT:     {{bv %r0\(%r2\)|bve \(%r2\)}}
; CHECK-NEXT:     subi 1, [[R]], %r28
define i32 @une_double(double %a, double %b) {
  %c = fcmp une double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}

; A double loaded only to be compared stays in the floating-point registers.
; CHECK-LABEL:  ldcmp:
; CHECK:          fldds 0(%r26), [[A:%fr[0-9]+]]
; NARROW:         fcmp,dbl,< [[A]], %fr7
; WIDE:           fcmp,dbl,< [[A]], %fr5
define i32 @ldcmp(ptr %p, double %b) {
  %a = load double, ptr %p
  %c = fcmp olt double %a, %b
  %z = zext i1 %c to i32
  ret i32 %z
}
