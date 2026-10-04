; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE

; An alias of a function is a function: its address is a plabel, as gcc gives
; it.  C++ complete-object destructors are aliases of the base-object ones, and
; one passed to __cxa_atexit as a bare code address ran at exit with the
; caller's %r19, so its own import stubs jumped to garbage, and one in a vtable
; did the same on every virtual call.

@a = alias void (), ptr @h
@p = global ptr @a
@vt = constant { [2 x ptr] } { [2 x ptr] [ptr null, ptr @a] }

define void @h() {
  ret void
}

; CHECK-LABEL: k:
; CHECK: addil LT'[[PL:\.LPL[0-9]+]], %r19
; CHECK-NEXT: ldw RT'[[PL]](%r1), %r28
; CHECK: [[PL]]:
; CHECK-NEXT: .long P%a
; WIDE-LABEL: k:
; WIDE: addil LT'[[PL:\.LPL[0-9]+]], %r27
; WIDE-NEXT: ldd RT'[[PL]](%r1), %r28
; WIDE: [[PL]]:
; WIDE-NEXT: .quad P%a
define ptr @k() {
  ret ptr @a
}

; CHECK-LABEL: p:
; CHECK-NEXT: .long P%a
; WIDE-LABEL: p:
; WIDE-NEXT: .quad P%a

; CHECK-LABEL: vt:
; CHECK-NEXT: .long 0
; CHECK-NEXT: .long P%a
; WIDE-LABEL: vt:
; WIDE-NEXT: .quad 0
; WIDE-NEXT: .quad P%a
