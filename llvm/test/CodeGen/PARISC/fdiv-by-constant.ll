; A double divided by a constant is a multiply by the rounded reciprocal and
; a fused correction, with an fdiv for dividends out of range.
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa7100 < %s \
; RUN:   | FileCheck %s --check-prefix=OFF
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:   -parisc-expand-fdiv-by-constant=false < %s | FileCheck %s --check-prefix=OFF

; CHECK:       .LCPI0_0:
; CHECK-NEXT:  .quad 0x3fbc71c71c71c71c
; CHECK:       .LCPI0_1:
; CHECK-NEXT:  .quad 0xc022000000000000
; CHECK:       .LCPI0_2:
; CHECK-NEXT:  .quad 0x03f0000000000000
; CHECK:       .LCPI0_3:
; CHECK-NEXT:  .quad 0x7dd0000000000000
; CHECK-LABEL: by9:
; CHECK:         fabs,dbl %fr5, [[ABS:%fr[0-9]+]]
; CHECK:         fcmp,dbl,>= [[ABS]],
; CHECK:         fcmp,dbl,<= [[ABS]],
; CHECK:         fmpy,dbl %fr5, [[Y:%fr[0-9]+]], [[Q:%fr[0-9]+]]
; CHECK:         fmpyfadd,dbl [[Q]], [[NC:%fr[0-9]+]], %fr5, [[R:%fr[0-9]+]]
; CHECK:         fmpyfadd,dbl [[R]], [[Y]], [[Q]], %fr4
; CHECK:         fdiv,dbl %fr5, {{%fr[0-9]+}}, %fr4
; OFF-LABEL:   by9:
; OFF-NOT:       fmpy
; OFF:           fdiv,dbl
define double @by9(double %x) {
  %d = fdiv double %x, 9.000000e+00
  ret double %d
}

; CHECK-LABEL: by_var:
; CHECK-NOT:     fmpy
; CHECK:         fdiv,dbl
define double @by_var(double %x, double %c) {
  %d = fdiv double %x, %c
  ret double %d
}

; |C| = 3e10 is above 2^30.
; CHECK-LABEL: by_large:
; CHECK-NOT:     fmpy
; CHECK:         fdiv,dbl
define double @by_large(double %x) {
  %d = fdiv double %x, 3.000000e+10
  ret double %d
}

; The conversion, through memory, hides the divide.
; CHECK-LABEL: of_int:
; CHECK-NOT:     fmpy
; CHECK:         fdiv,dbl
define double @of_int(i32 %i) {
  %x = sitofp i32 %i to double
  %d = fdiv double %x, 9.000000e+00
  ret double %d
}

; CHECK-LABEL: float_by9:
; CHECK-NOT:     fmpy
; CHECK:         fdiv,sgl
define float @float_by9(float %x) {
  %d = fdiv float %x, 9.000000e+00
  ret float %d
}

; CHECK-LABEL: optsize:
; CHECK-NOT:     fmpy
; CHECK:         fdiv,dbl
define double @optsize(double %x) optsize {
  %d = fdiv double %x, 9.000000e+00
  ret double %d
}

; CHECK-LABEL: strict:
; CHECK-NOT:     fmpy
; CHECK:         fdiv,dbl
define double @strict(double %x) strictfp {
  %d = call double @llvm.experimental.constrained.fdiv.f64(double %x, double 9.000000e+00, metadata !"round.dynamic", metadata !"fpexcept.strict") strictfp
  ret double %d
}
