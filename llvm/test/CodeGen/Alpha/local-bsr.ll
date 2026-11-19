; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-local-bsr=0 < %s \
; RUN:   | FileCheck %s --check-prefix=OFF
; RUN: llc -mtriple=alpha-unknown-linux-gnu -function-sections < %s \
; RUN:   | FileCheck %s --check-prefix=OFF
; RUN: llc -mtriple=alpha-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-objdump -dr - | FileCheck %s --check-prefix=OBJ

; A function defined in this object and in the caller's section runs on the
; caller's gp, and a bsr reaches it: the call is `bsr $26, f !samegp`, with no
; procedure value to load and no gp to reload afterwards, as gcc does.

@g = dso_local global i64 0

define internal i64 @local(i64 %x) noinline {
  %v = load i64, ptr @g
  %r = add i64 %x, %v
  ret i64 %r
}

define dso_local i64 @exact(i64 %x) noinline {
  %r = mul i64 %x, 3
  ret i64 %r
}

; CHECK-LABEL: call_local:
; CHECK:      bsr $26, local{{[[:space:]]+}}!samegp
; CHECK-NOT:  ldgp $29, 0($26)
; CHECK:      bsr $26, exact{{[[:space:]]+}}!samegp
; CHECK-NOT:  ldgp $29, 0($26)
; CHECK:      ret
; OFF-LABEL:  call_local:
; OFF-NOT:    bsr
; OFF:        jsr $26, ($27)
; OFF-NEXT:   ldgp $29, 0($26)
; OBJ-LABEL:  <call_local>:
; OBJ:        bsr $26,
; OBJ-NEXT:   R_ALPHA_BRSGP local
; OBJ:        bsr $26,
; OBJ-NEXT:   R_ALPHA_BRSGP exact
define i64 @call_local(i64 %x) {
  %a = call i64 @local(i64 %x)
  %b = call i64 @exact(i64 %a)
  %c = load i64, ptr @g
  %r = add i64 %b, %c
  ret i64 %r
}

; Another object may supply the definition the linker keeps for a weak or
; linkonce function, so the call goes through the GOT.
define weak i64 @weak(i64 %x) noinline {
  ret i64 %x
}
define linkonce_odr dso_local i64 @once(i64 %x) noinline {
  ret i64 %x
}
; CHECK-LABEL: call_replaceable:
; CHECK-NOT:  bsr
; CHECK:      jsr $26, ($27)
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK:      jsr $26, ($27)
; CHECK-NEXT: ldgp $29, 0($26)
define i64 @call_replaceable(i64 %x) {
  %a = call i64 @weak(i64 %x)
  %b = call i64 @once(i64 %a)
  ret i64 %b
}

; A function in another section may be placed anywhere.
define dso_local i64 @elsewhere(i64 %x) noinline section ".text.other" {
  ret i64 %x
}
; CHECK-LABEL: call_elsewhere:
; CHECK-NOT:  bsr
; CHECK:      jsr $26, ($27)
; CHECK-NEXT: ldgp $29, 0($26)
define i64 @call_elsewhere(i64 %x) {
  %a = call i64 @elsewhere(i64 %x)
  %b = add i64 %a, 1
  ret i64 %b
}
