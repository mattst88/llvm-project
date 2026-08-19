; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -mattr=+ieee < %s \
; RUN:   | FileCheck %s --check-prefixes=SU,SU-OPT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -mattr=+ieee -O0 < %s \
; RUN:   | FileCheck %s --check-prefixes=SU,SU-O0
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -mattr=+ieee \
; RUN:     -global-isel < %s | FileCheck %s --check-prefixes=SU,SU-OPT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s \
; RUN:   | FileCheck %s --check-prefix=PLAIN

; Under -mieee the operating system completes an underflowing or exceptional
; floating-point instruction in software: it re-executes the instruction from
; its input registers after the hardware has already written its own result to
; the destination.  If the destination is also an input, the handler reads that
; result instead of the operand -- `mult/su $f1, $f10, $f1' whose product
; underflows becomes 0 * $f10 -- so no /s instruction may write a register it
; reads (Architecture Handbook 4.7.7.3.1).  gcc keeps to it with earlyclobber
; destinations whenever alpha_fptm >= ALPHA_FPTM_SU.  Without -mieee there is no
; software completion and the register may be reused.

define double @chain(double %a, double %b, double %c) {
; SU-LABEL: chain:
; SU:         mult/su $f16, $f17, $f0
; SU-NEXT:    addt/su $f0, $f18, $f1
; SU-NEXT:    divt/su $f1, $f16, $f0
; PLAIN-LABEL: chain:
; PLAIN:         mult $f16, $f17, $f0
; PLAIN-NEXT:    addt $f0, $f18, $f0
; PLAIN-NEXT:    divt $f0, $f16, $f0
  %m = fmul double %a, %b
  %s = fadd double %m, %c
  %d = fdiv double %s, %a
  ret double %d
}

; cvtst/s is the /s form under a mnemonic of its own.
define double @widen(float %a, double %b) {
; SU-LABEL: widen:
; SU:         cvtst/s $f16, $f1
; SU-NEXT:    subt/su $f1, $f17, $f0
; PLAIN-LABEL: widen:
; PLAIN:         cpys $f16, $f16, $f0
; PLAIN-NEXT:    subt $f0, $f17, $f0
  %w = fpext float %a to double
  %r = fsub double %w, %b
  ret double %r
}

define double @root(double %a) {
; SU-LABEL: root:
; SU:         sqrtt/su $f16, $f1
; SU-NEXT:    mult/su $f1, $f16, $f0
; PLAIN-LABEL: root:
; PLAIN:         sqrtt $f16, $f0
; PLAIN-NEXT:    mult $f0, $f16, $f0
  %s = call double @llvm.sqrt.f64(double %a)
  %r = fmul double %s, %a
  ret double %r
}

; Float-to-integer takes /svc, which is a software-completion form too.
define i64 @trunc(double %a, double %b) {
; SU-LABEL: trunc:
; SU-OPT:     addt/su $f16, $f17, $f0
; SU-OPT-NEXT: cvttq/svc $f0, $f1
; SU-O0:      addt/su $f16, $f17, $f1
; SU-O0-NEXT: cvttq/svc $f1, $f0
; PLAIN-LABEL: trunc:
; PLAIN:         addt $f16, $f17, $f0
; PLAIN-NEXT:    cvttq/c $f0, $f0
  %s = fadd double %a, %b
  %i = fptosi double %s to i64
  ret i64 %i
}

declare double @llvm.sqrt.f64(double)
