; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   < %s | FileCheck %s

; The linker may keep another object's copy of a weak or comdat function, and
; when it splits the GOT that copy may run on another gp.  So a tail call to one
; may return on a foreign gp, as a tail call to a declaration may: the function
; making it is marked .prologue 2, and a local call to that function reloads gp.

$comdat = comdat any

@w = dso_local global i64 0

define linkonce_odr dso_local void @once() noinline {
  store i64 1, ptr @w
  ret void
}

define dso_local void @comdat() noinline comdat {
  store i64 2, ptr @w
  ret void
}

define dso_local void @strong() noinline {
  store i64 3, ptr @w
  ret void
}

; CHECK-LABEL: tail_once:
; CHECK:       .prologue 2
; CHECK:       jmp $31, ($27)
define dso_local void @tail_once() noinline {
  store i64 5, ptr @w
  tail call void @once()
  ret void
}

; CHECK-LABEL: call_tail_once:
; CHECK:       sr $26,
; CHECK-NEXT:  ldgp $29, 0($26)
define dso_local i64 @call_tail_once() {
  call void @tail_once()
  %v = load i64, ptr @w
  ret i64 %v
}

; CHECK-LABEL: tail_comdat:
; CHECK:       .prologue 2
; CHECK:       jmp $31, ($27)
define dso_local void @tail_comdat() noinline {
  store i64 5, ptr @w
  tail call void @comdat()
  ret void
}

; A strong definition is the one that will be linked.
; CHECK-LABEL: tail_strong:
; CHECK:       .prologue 1
; CHECK:       br $31, strong
define dso_local void @tail_strong() noinline {
  store i64 5, ptr @w
  tail call void @strong()
  ret void
}
