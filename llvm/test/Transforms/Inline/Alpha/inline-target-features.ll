; RUN: opt -mtriple=alpha-unknown-linux-gnu -S -passes=inline < %s | FileCheck %s
; RUN: opt -mtriple=alpha-unknown-linux-gnu -S -passes='cgscc(inline)' < %s | FileCheck %s

; The rounding mode is part of what a floating-point operation computes, and a
; function that may not touch the floating-point registers cannot take in one
; that does, so these have to be the same in the caller and the callee.

define internal double @add_nearest(double %a, double %b) {
  %r = fadd double %a, %b
  ret double %r
}

define internal double @add_chopped(double %a, double %b) "target-features"="+fpround-chopped" {
  %r = fadd double %a, %b
  ret double %r
}

define internal i64 @plain(i64 %a) {
  %r = add i64 %a, 1
  ret i64 %r
}

; CHECK-LABEL: @chopped_calls_nearest(
; CHECK:       call double @add_nearest(
define double @chopped_calls_nearest(double %a, double %b) "target-features"="+fpround-chopped" {
  %r = call double @add_nearest(double %a, double %b)
  ret double %r
}

; CHECK-LABEL: @nearest_calls_chopped(
; CHECK:       call double @add_chopped(
define double @nearest_calls_chopped(double %a, double %b) {
  %r = call double @add_chopped(double %a, double %b)
  ret double %r
}

; CHECK-LABEL: @chopped_calls_chopped(
; CHECK-NEXT:  fadd double
define double @chopped_calls_chopped(double %a, double %b) "target-features"="+fpround-chopped" {
  %r = call double @add_chopped(double %a, double %b)
  ret double %r
}

; CHECK-LABEL: @no_fp_regs_calls_plain(
; CHECK:       call i64 @plain(
define i64 @no_fp_regs_calls_plain(i64 %a) "target-features"="+no-fp-regs" {
  %r = call i64 @plain(i64 %a)
  ret i64 %r
}

; A feature that only adds instructions still lets a callee without it in.
; CHECK-LABEL: @bwx_calls_plain(
; CHECK-NEXT:  add i64
define i64 @bwx_calls_plain(i64 %a) "target-features"="+bwx" {
  %r = call i64 @plain(i64 %a)
  ret i64 %r
}
