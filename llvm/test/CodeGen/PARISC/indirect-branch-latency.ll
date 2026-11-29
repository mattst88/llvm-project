; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -O2 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 -O2 \
; RUN:   -parisc-indirect-branch-latency=false -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=OFF

; Nothing past an indirect branch issues until its target is loaded, so the
; table loads go first and the independent add fills in behind them.

@table = external global [4 x ptr]

define i32 @dispatch(i32 %i, ptr %base, i32 %off) {
; CHECK-LABEL: dispatch:
; CHECK:       zdep %r24, 27, 28, [[X:%r[0-9]+]]
; CHECK-NEXT:  addil LT'table, %r27
; CHECK-NEXT:  ldw RT'table(%r1), [[T:%r[0-9]+]]
; CHECK-NEXT:  ldwx,s %r26([[T]]), [[T]]
; CHECK-NEXT:  add,l %r25, [[X]], [[X]]
; CHECK-NEXT:  bv,n %r0([[T]])
;
; OFF-LABEL: dispatch:
; OFF:       zdep %r24, 27, 28, [[X:%r[0-9]+]]
; OFF-NEXT:  add,l %r25, [[X]], [[X]]
; OFF-NEXT:  addil LT'table, %r27
entry:
  %x = shl i32 %off, 4
  %p = getelementptr i8, ptr %base, i32 %x
  %slot = getelementptr [4 x ptr], ptr @table, i32 0, i32 %i
  %target = load ptr, ptr %slot
  indirectbr ptr %target, [label %a, label %b]

a:
  %va = load i32, ptr %p
  ret i32 %va

b:
  %pb = getelementptr i8, ptr %p, i32 4
  %vb = load i32, ptr %pb
  ret i32 %vb
}
