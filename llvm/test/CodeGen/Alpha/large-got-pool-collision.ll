; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic \
; RUN:   -mattr=+large-got < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic -O0 \
; RUN:   -global-isel -global-isel-abort=1 -mattr=+large-got < %s | FileCheck %s

; The -mlarge-got pointer for a symbol is named after it, but the name is only
; a hint: a global of that name the program defines itself holds whatever the
; program stores there, and must not be loaded as the symbol's address.

@ext = external global i64
@".alpha.got.ext" = private global ptr @ext

; CHECK-LABEL: clobber:
; CHECK:      ldq ${{[0-9]+}}, .L.alpha.got.ext{{[.0-9]+}}($[[#]]) !gprellow
; CHECK:      ret
define i64 @clobber(ptr %p) {
  store ptr %p, ptr @".alpha.got.ext"
  %v = load i64, ptr @ext
  ret i64 %v
}

; CHECK:      .L.alpha.got.ext:
; CHECK-NEXT: .8byte ext
; CHECK:      .L.alpha.got.ext{{[.0-9]+}}:
; CHECK-NEXT: .8byte ext
