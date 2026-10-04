; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,DAG
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,GISEL
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE

; %r19 holds the linkage-table pointer, and a call may leave the callee's
; there.  As gcc does, the caller copies its own to a callee-saved register on
; entry and back into %r19 after a call, but only where something reads %r19
; again: a linkage-table load or another call.  A function whose last call has
; nothing after it keeps nothing, and one that makes no call leaves %r19 alone.
; The copy back being gone must not let a linkage-table load that was selected
; before the call sink below it, where it would read the callee's %r19.  The
; wide ABI's pointer is %r27, and a call leaves it alone.

@x = external global i32
declare void @g()
declare i32 @h(i32)

; CHECK-LABEL: last_call:
; CHECK-NOT:     %r19
; CHECK:         bl g, %r2
; CHECK-NOT:     %r19
; CHECK:         bv %r0(%r2)
; WIDE-LABEL:  last_call:
; WIDE-NOT:      %r19
; WIDE:          b,l g, %r2
; WIDE-NOT:      %r19
; WIDE:          bve (%r2)
define void @last_call() {
  call void @g()
  ret void
}

; CHECK-LABEL: load_after_call:
; DAG:           bl g, %r2
; DAG-NEXT:      copy %r19, %r[[S:[0-9]+]]
; DAG-NEXT:      copy %r[[S]], %r19
; DAG-NEXT:      addil LT'x, %r19
; GISEL:         addil LT'x, %r19
; GISEL:         bl g, %r2
; CHECK-NOT:     %r19
; CHECK:         bv %r0(%r2)
; WIDE-LABEL:  load_after_call:
; WIDE:          b,l g, %r2
; WIDE:          addil LT'x, %r27
define i32 @load_after_call() {
  call void @g()
  %v = load i32, ptr @x
  ret i32 %v
}

; The load is on one path out of the call's block.  GlobalISel selects the
; address in the entry block; it stays there.
; CHECK-LABEL: load_on_one_path:
; DAG:           copy %r19, %r[[S:[0-9]+]]
; DAG:           bl h, %r2
; DAG-NEXT:      ldo 1(%r0), %r26
; DAG-NEXT:      comb,= {{%r[0-9]+}}, %r0, .LBB2_2
; DAG-NEXT:      copy %r[[S]], %r19
; DAG-NEXT:    ; %bb.1:
; DAG-NEXT:      addil LT'x, %r19
; GISEL:         addil LT'x, %r19
; GISEL:         bl h, %r2
; CHECK-NOT:     %r19
; CHECK:         .Lfunc_end2:
; WIDE-LABEL:  load_on_one_path:
; WIDE:          b,l h, %r2
; WIDE:          addil LT'x, %r27
define i32 @load_on_one_path(i1 %c) {
  %r = call i32 @h(i32 1)
  br i1 %c, label %a, label %b
a:
  %v = load i32, ptr @x
  ret i32 %v
b:
  ret i32 %r
}

; CHECK-LABEL: two_calls:
; CHECK:         bl g, %r2
; CHECK-NEXT:    copy %r19, %r[[S:[0-9]+]]
; CHECK-NEXT:    bl g, %r2
; CHECK-NEXT:    copy %r[[S]], %r19
; CHECK-NOT:     %r19
; CHECK:         bv %r0(%r2)
define void @two_calls() {
  call void @g()
  call void @g()
  ret void
}

; CHECK-LABEL: no_call:
; CHECK-NOT:     copy {{.*}}%r19
; CHECK:         addil LT'x, %r19
; CHECK:         bv %r0(%r2)
; CHECK-NEXT:    stw
; WIDE-LABEL:  no_call:
; WIDE:          addil LT'x, %r27
define void @no_call() {
  store i32 1, ptr @x
  ret void
}
