; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mattr=+no-fp-regs < %s \
; RUN:   | FileCheck %s

; An integer division divides in the floating-point unit, but not in a function
; that must not touch the floating-point registers, as none of a kernel's may.

; CHECK-LABEL: sdiv32:
; CHECK-NOT:   {{ldt|stt|cvt|divt|__floatdidf|__divdf3}}
; CHECK:       __divl
; CHECK-NOT:   {{ldt|stt|cvt|divt|__floatdidf|__divdf3}}
; CHECK:       .end sdiv32
define i32 @sdiv32(i32 %a, i32 %b) noimplicitfloat {
  %q = sdiv i32 %a, %b
  ret i32 %q
}

; CHECK-LABEL: urem32:
; CHECK-NOT:   {{ldt|stt|cvt|divt|__floatdidf|__divdf3}}
; CHECK:       __remlu
; CHECK-NOT:   {{ldt|stt|cvt|divt|__floatdidf|__divdf3}}
; CHECK:       .end urem32
define i32 @urem32(i32 %a, i32 %b) noimplicitfloat {
  %q = urem i32 %a, %b
  ret i32 %q
}

; A quadword division tests for operands that fit in 32 bits, and divides those
; as longwords.
; CHECK-LABEL: udiv64:
; CHECK-NOT:   {{ldt|stt|cvt|divt|__floatdidf|__divdf3}}
; CHECK:       .end udiv64
define i64 @udiv64(i64 %a, i64 %b) noimplicitfloat {
  %q = udiv i64 %a, %b
  ret i64 %q
}
