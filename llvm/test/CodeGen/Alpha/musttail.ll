; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-readelf -rs - | FileCheck --check-prefix=OBJ %s
; A caller in this module reaches a function with a bsr under -msmall-text and
; keeps no gp reload; under -msmall-data every dso-local callee counts as
; sharing our gp.  Either way a function may not return on a foreign gp.
; RUN: not --crash llc -mtriple=alpha-unknown-linux-gnu -mattr=+small-text \
; RUN:   < %s 2>&1 | FileCheck --check-prefix=ERR %s
; RUN: not --crash llc -mtriple=alpha-unknown-linux-gnu -mattr=+small-data \
; RUN:   < %s 2>&1 | FileCheck --check-prefix=ERR %s

; musttail is a guarantee the front end has already made to the user: the
; caller's frame is gone before the callee runs.  When the tail call cannot be
; made, emitting an ordinary call instead would trade a compile-time error for
; unbounded stack growth at run time, so the backend must refuse.
; ERR: failed to perform tail call elimination on a call site marked musttail

; A musttail call the backend can honour is lowered like any other tail call.
; CHECK-LABEL: good:
; CHECK-NOT:  stq $26
; CHECK:      jmp $31, ($27)
; CHECK-NOT:  ret
define dso_local i64 @target(i64 %x) {
  ret i64 %x
}
define i64 @good(i64 %x) {
  %r = musttail call i64 @target(i64 %x)
  ret i64 %r
}

; A callee that is indirect, or not known to share our gp, may leave its own gp
; in $29 when it returns to our caller.  An ordinary tail call is refused for
; that, but musttail can still be honoured: the caller has to reload gp after
; calling us, which it does unless the linker relaxes the call on the belief
; that we run on its gp.  Two things give that away, and both are withheld:
; the st_other marking .prologue 0 and 1 set (.prologue 2 sets none), and the
; R_ALPHA_GPDISP with an addend of 4 an adjacent ldah/lda pair carries at the
; entry point.
; CHECK-LABEL: indirect:
; CHECK:      .prologue 2
; CHECK-NEXT: # %bb.0:
; CHECK-NEXT: ldah $29, 0($27) !gpdisp![[#SEQ:]]
; CHECK-NEXT: unop
; CHECK-NEXT: lda $29, 0($29) !gpdisp![[#SEQ]]
; CHECK-DAG:  ldq $17, 0(
; CHECK-DAG:  bis $31, $16, $27
; CHECK:      jmp $31, ($27), 0
@g = global i64 0
define dso_local i64 @indirect(ptr %fp, i64 %x) {
  %v = load i64, ptr @g
  %r = musttail call i64 %fp(ptr %fp, i64 %v)
  ret i64 %r
}

; A musttail call to such a function passes the foreign gp on as well.
; CHECK-LABEL: via:
; CHECK:      .prologue 2
; CHECK:      ldq $27, indirect($29)
; CHECK-NEXT: jmp $31, ($27) !lituse_jsr
define dso_local i64 @via(ptr %fp, i64 %x) {
  %r = musttail call i64 @indirect(ptr %fp, i64 %x)
  ret i64 %r
}

; An ordinary tail call to it is an ordinary call, which reloads gp.
; CHECK-LABEL: sib:
; CHECK:      .prologue 1
; CHECK-NEXT: # %bb.0:
; CHECK-NEXT: ldgp $29, 0($27)
; CHECK:      ldq $27, via($29)
; CHECK-NEXT: jsr $26, ($27) !lituse_jsr
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK:      ret
define i64 @sib(ptr %fp, i64 %x) {
  %r = tail call i64 @via(ptr %fp, i64 %x)
  ret i64 %r
}

; The entry gp loads of good and then indirect, and the symbols' st_other.
; OBJ:      R_ALPHA_GPDISP 4
; OBJ-NEXT: R_ALPHA_LITERAL {{.*}} target + 0
; OBJ-NEXT: R_ALPHA_LITUSE 3
; OBJ-NEXT: R_ALPHA_GPDISP 8
; OBJ:      FUNC GLOBAL DEFAULT 2 indirect
; OBJ:      FUNC GLOBAL DEFAULT 2 via
; OBJ-NEXT: FUNC GLOBAL DEFAULT [<other: 0x88>] 2 sib
