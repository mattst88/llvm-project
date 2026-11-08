; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs \
; RUN:     -parisc-enable-split-fast-path=false < %s | FileCheck %s

; The branch folder moves %return.early (a copy and a branch to %return,
; its layout successor at that point) up behind a predecessor that does not
; fall through.  It counts a block whose branch goes to the next block as
; falling through, so it appends a branch to that block.  analyzeBranch must
; delete the existing branch when allowed to modify the block, or two
; unconditional branches are left behind; the delay-slot filler then sends
; the second one to a label that is never emitted, which failed in the
; assembler as "Undefined temporary symbol".  Reduced from CPython built
; with -fprofile-use.

; CHECK-LABEL: f:
; CHECK:       ; %return.early
; CHECK-NEXT:    b .LBB0_[[RET:[0-9]+]]
; CHECK-NEXT:    copy %r0, %r28
; CHECK-NEXT:  .LBB0_{{[0-9]+}}: ; %if.else
; CHECK:       .LBB0_[[RET]]: ; %return
; CHECK-NEXT:    ldw -84(%r30), %r2
; CHECK-NEXT:    bv %r0(%r2)

define fastcc i32 @f(i1 %cmp, i1 %cmp.not) {
entry:
  br i1 %cmp, label %if.then, label %if.end

if.then:
  tail call void null(ptr null, ptr null)
  br label %return

if.end:
  br i1 %cmp, label %do.body, label %if.else

do.body:
  %cmp.not1 = xor i1 %cmp, false
  br i1 %cmp, label %return, label %if.end.i.i24

if.end.i.i24:
  tail call void null(ptr null)
  ret i32 0

if.else:
  br i1 %cmp, label %return, label %if.then8

if.then8:
  store ptr null, ptr null, align 4
  br label %return

return:
  %retval.0 = phi i32 [ 1, %if.then ], [ 0, %if.then8 ], [ 0, %if.else ], [ 0, %do.body ]
  ret i32 %retval.0

; uselistorder directives
  uselistorder i1 %cmp, { 1, 0, 2, 3, 4 }
}
