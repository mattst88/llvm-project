; preserve_none, for an interpreter whose handlers tail-call each other
; through a table: integer arguments in %r4-%r18, which the handlers pass on
; unmoved across their C calls; only %rp and the frame pointer %r3 kept for
; the caller.  An indirect tail call expands $$dyncall's plabel check inline,
; or is a plain bv through a code address: one loaded from a constant table of
; local functions that is only loaded and called (which then holds addresses,
; not plabels), or from any constant table of local functions outside PIC.
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs \
; RUN:   -relocation-model=pic < %s | FileCheck %s --check-prefix=PIC

@ext = external global [256 x ptr]
@tab = internal constant [2 x ptr] [ptr @op, ptr @opcall]

declare i32 @helper(ptr, i32)

; A handler that only dispatches keeps %rp where it is.
; CHECK-LABEL: op:
; CHECK-NOT:     %r2
; CHECK:         ldh,mb 2(%r7), [[W:%r[0-9]+]]
; CHECK:         extru [[W]], 31, 8, %r8
; CHECK-NOT:     bb,
; CHECK:         bv,n %r0(%r21)
; PIC-LABEL:   op:
; PIC-NOT:       bb,
; PIC:           bv,n %r0(%r21)
define internal preserve_nonecc void @op(ptr %f, ptr %sp, ptr %ts, ptr %ip, i32 %arg) {
  %n = getelementptr i16, ptr %ip, i32 1
  %w = load i16, ptr %n
  %opc = lshr i16 %w, 8
  %o = zext i16 %opc to i32
  %a16 = and i16 %w, 255
  %a = zext i16 %a16 to i32
  %e = getelementptr ptr, ptr @tab, i32 %o
  %h = load ptr, ptr %e
  musttail call preserve_nonecc void %h(ptr %f, ptr %sp, ptr %ts, ptr %n, i32 %a)
  ret void
}

; Its arguments stay in %r4-%r8 across a C call, unsaved.
; CHECK-LABEL: opcall:
; CHECK:         stw %r2, -20(%r30)
; CHECK-NOT:     stw %r{{[4-8]}},
; CHECK:         copy %r4, %r26
; CHECK:         bl helper, %r2
; CHECK:         stw,ma %r28,4(%r5)
; CHECK:         ldw -84(%r30), %r2
; CHECK:         bv,n %r0(%r21)
define internal preserve_nonecc void @opcall(ptr %f, ptr %sp, ptr %ts, ptr %ip, i32 %arg) {
  %r = call i32 @helper(ptr %f, i32 %arg)
  store i32 %r, ptr %sp
  %sp1 = getelementptr i32, ptr %sp, i32 1
  %n = getelementptr i16, ptr %ip, i32 1
  %w = load i16, ptr %n
  %opc = lshr i16 %w, 8
  %o = zext i16 %opc to i32
  %a16 = and i16 %w, 255
  %a = zext i16 %a16 to i32
  %e = getelementptr ptr, ptr @tab, i32 %o
  %h = load ptr, ptr %e
  musttail call preserve_nonecc void %h(ptr %f, ptr %sp1, ptr %ts, ptr %n, i32 %a)
  ret void
}

; A table the linker may fill with plabels keeps the check.
; CHECK-LABEL: opext:
; CHECK:         bb,>=,n %r22, 30,
; CHECK-NEXT:    depwi 0, 31, 2, %r22
; CHECK-NEXT:    ldw 4(%r22), %r19
; CHECK-NEXT:    ldw 0(%r22), %r22
; CHECK:         bv,n %r0(%r22)
define preserve_nonecc void @opext(ptr %f, ptr %sp, ptr %ts, ptr %ip, i32 %arg) {
  %e = getelementptr ptr, ptr @ext, i32 %arg
  %h = load ptr, ptr %e
  musttail call preserve_nonecc void %h(ptr %f, ptr %sp, ptr %ts, ptr %ip, i32 %arg)
  ret void
}

; A C caller saves the registers the handlers use, but not its frame pointer.
; CHECK-LABEL: entry:
; CHECK-NOT:     stw %r3,
; CHECK:         stw %r4,
; CHECK:         stw %r18,
; CHECK-NOT:     stw %r3,
; CHECK:         bl opcall, %r2
define void @entry(ptr %f, ptr %sp, ptr %ts, ptr %ip) {
  call preserve_nonecc void @opcall(ptr %f, ptr %sp, ptr %ts, ptr %ip, i32 0)
  ret void
}

; The C convention's indirect musttail is the same branch.
; CHECK-LABEL: cindirect:
; CHECK:         bb,>=,n %r22, 30,
; CHECK:         bv,n %r0(%r22)
@fp = global ptr null
define void @cindirect(ptr %p) {
  %f = load ptr, ptr @fp
  musttail call void %f(ptr %p)
  ret void
}

; A table whose address escapes may hold plabels: PIC keeps the check.
; CHECK-LABEL: opesc:
; CHECK-NOT:     bb,
; CHECK:         bv,n %r0(%r21)
; PIC-LABEL:   opesc:
; PIC:           bb,>=,n %r22, 30,
; PIC:           bv,n %r0(%r22)
@esc = internal constant [2 x ptr] [ptr @op, ptr @opcall]
@escaped = global ptr @esc
define internal preserve_nonecc void @opesc(ptr %f, ptr %sp, ptr %ts, ptr %ip, i32 %arg) {
  %e = getelementptr ptr, ptr @esc, i32 %arg
  %h = load ptr, ptr %e
  musttail call preserve_nonecc void %h(ptr %f, ptr %sp, ptr %ts, ptr %ip, i32 %arg)
  ret void
}

; CHECK-LABEL: tab:
; CHECK-NEXT:    .long op
; CHECK-NEXT:    .long opcall
; CHECK-LABEL: esc:
; CHECK-NEXT:    .long P%op
; CHECK-NEXT:    .long P%opcall
