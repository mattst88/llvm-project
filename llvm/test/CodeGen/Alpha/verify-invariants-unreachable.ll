; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -trap-unreachable \
; RUN:     -relocation-model=pic -alpha-check-invariants=true < %s | FileCheck %s

; At -O0 a switch whose default is unreachable branches straight to its one
; case, but the default's block stays in the function with no predecessors,
; holding the trap.  The trap is a call to abort, which loads its procedure
; value through $29.  The B4 invariant must not report that read: no path
; reaches it, so there is no global pointer it could be missing.  It did, and
; stopped every unoptimized Rust build, since rustc always sets TrapUnreachable.

target triple = "alpha-unknown-linux-gnu"

; CHECK-LABEL: f:
; CHECK:       ldgp $29, 0($27)
; CHECK:       ldq $27, abort($29){{.*}}!literal
; CHECK:       jsr $26, ($27), abort
define ptr @f(i64 %x) {
start:
  switch i64 %x, label %bb1 [
    i64 0, label %bb4
  ]
bb1:
  unreachable
bb4:
  ret ptr null
}
