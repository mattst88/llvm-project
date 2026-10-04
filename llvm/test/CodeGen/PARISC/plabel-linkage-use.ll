; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -stop-after=finalize-isel < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic -stop-after=finalize-isel < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE

; A function's plabel is loaded through the linkage table, so the pseudo reads
; %r19 (%dp wide) and must say so, or the copy that restores it after a call
; can be scheduled past the load.  A dynamic allocation's address reads only
; the stack pointer.

declare void @h()
declare void @use(ptr, ptr)

define void @f(i32 %n) {
; CHECK: DYNALLOC_ADDR %{{[0-9]+}}{{$}}
; CHECK: LOAD_FUNC_PLABEL @h, implicit $r19{{$}}
; WIDE: DYNALLOC_ADDR64 %{{[0-9]+}}{{$}}
; WIDE: LOAD_FUNC_PLABEL64 @h, implicit $r27{{$}}
  %a = alloca i8, i32 %n
  call void @use(ptr @h, ptr %a)
  ret void
}
