; On PA2.0 an inline $$dyncall ends in bve,l, whose delay slot runs after the
; whole expansion: the delay-slot filler may move an earlier instruction there
; that leaves alone what the expansion reads and writes (%r22, %r19, %r1,
; %r2, %r31, %dp) and that is neither a store, which the descriptor loads
; might read, nor a load.
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -relocation-model=pic \
; RUN:   -verify-machineinstrs -disable-parisc-delay-filler < %s \
; RUN:   | FileCheck %s --check-prefix=NOFILL
; RUN: llc -mtriple=hppa-unknown-linux-gnu -mcpu=pa8000 -relocation-model=pic \
; RUN:   -filetype=obj < %s \
; RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=OBJ

; An argument copy fills the slot; the stored argument stays put.
define i32 @store_arg(ptr %f, i32 %a, i32 %b, i32 %c, i32 %e) {
; CHECK-LABEL: store_arg:
; CHECK:         stw %r20, -52(%r30)
; CHECK:         bb,>=,n %r22, 30, [[L:\.Ltmp[0-9]+]]
; CHECK-NEXT:    depwi 0, 31, 2, %r22
; CHECK-NEXT:    ldw 4(%r22), %r19
; CHECK-NEXT:    ldw 0(%r22), %r22
; CHECK-NEXT:  [[L]]:
; CHECK-NEXT:    bve,l (%r22),%r2
; CHECK-NEXT:    copy %r0, %r23
; CHECK-NEXT:    ldw -84(%r30), %r2
; NOFILL-LABEL: store_arg:
; NOFILL:         bve,l (%r22),%r2
; NOFILL-NEXT:    nop
; OBJ-LABEL:   <store_arg>:
; OBJ:           30: bve,l (%r22),%r2
; OBJ-NEXT:      34: copy %r0, %r23
  %r = call i32 %f(i32 %a, i32 %b, i32 %c, i32 0, i32 %e)
  ret i32 %r
}

; The %r19 restore after the first call is overwritten by the second call's
; descriptor load only on one path, so it stays before the plabel check, as
; does the copy into %r22.
define void @r19_restore(ptr %f) {
; CHECK-LABEL: r19_restore:
; CHECK:         bve,l (%r22),%r2
; CHECK-NEXT:    nop
; CHECK-NEXT:    ldw -96(%r30), %r19
; CHECK-NEXT:    copy %r3, %r22
; CHECK-NEXT:    bb,>=,n %r22, 30,
; CHECK:         bve,l (%r22),%r2
; CHECK-NEXT:    nop
  call void %f()
  call void %f()
  ret void
}
