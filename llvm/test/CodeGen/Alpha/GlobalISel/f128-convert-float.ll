; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel -global-isel-abort=1 \
; RUN:   -mattr=+ieee -verify-machineinstrs < %s | FileCheck %s --check-prefix=IEEE

; A conversion between a double and an fp128 is a call into the OTS runtime, as
; on the SelectionDAG path: _OtsConvertFloatTX takes the double in $f16 and
; returns the fp128 in $16/$17, and _OtsConvertFloatXT takes the fp128 in
; $16/$17 and a rounding mode in $18 and returns the double in $f0.  The mode
; has bit 16 set unless trapping arithmetic was asked for.  A float goes through
; a double in hardware.

define fp128 @ext64(double %a) {
; CHECK-LABEL: ext64:
; CHECK:      cpys $f17, $f17, $f16
; CHECK-NEXT: ldq $27, _OtsConvertFloatTX($29)
; CHECK-NEXT: jsr $26, ($27), _OtsConvertFloatTX
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: ldq $0, {{[0-9]+}}($30)
; CHECK-NEXT: stq $16, 0($0)
; CHECK-NEXT: stq $17, 8($0)
  %r = fpext double %a to fp128
  ret fp128 %r
}

define fp128 @ext32(float %a) {
; CHECK-LABEL: ext32:
; CHECK:      cpys $f17, $f17, $f16
; CHECK:      jsr $26, ($27), _OtsConvertFloatTX
  %r = fpext float %a to fp128
  ret fp128 %r
}

define double @trunc64(fp128 %a) {
; CHECK-LABEL: trunc64:
; CHECK:      ldah $0, 1($31)
; CHECK-NEXT: lda $18, 2($0)
; CHECK-NEXT: ldq $27, _OtsConvertFloatXT($29)
; CHECK-NEXT: jsr $26, ($27), _OtsConvertFloatXT
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NOT:  cvtts
; CHECK:      ret
; IEEE-LABEL: trunc64:
; IEEE-NOT:   ldah
; IEEE:       lda $18, 2($31)
; IEEE-NEXT:  ldq $27, _OtsConvertFloatXT($29)
  %r = fptrunc fp128 %a to double
  ret double %r
}

define float @trunc32(fp128 %a) {
; CHECK-LABEL: trunc32:
; CHECK:      jsr $26, ($27), _OtsConvertFloatXT
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: cvtts $f0, $f0
  %r = fptrunc fp128 %a to float
  ret float %r
}
