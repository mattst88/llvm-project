; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; bzip2's `while (es > 0) { if (nblock >= nblockMAX) fail; tt[nblock++] = uc;
; es--; }`.  InstCombine has the latch test the count the iteration began
; with, after computing the next one, so the two overlap and the copy PHI
; elimination leaves at the end of the latch cannot be coalesced.  The test is
; moved above the decrement and the two share a register.  es, a signext
; argument, is compared without being sign-extended again.

define i32 @fill(ptr %tt, i32 signext %es, i64 %nblock, i64 %nmax, i32 signext %uc, ptr %out) nounwind {
; CHECK-LABEL: fill:
; CHECK:       # %body
; CHECK-NEXT:    # in Loop
; CHECK-NEXT:    stl $20, 0([[A:\$[0-9]+]])
; CHECK-NEXT:    addq [[A]], 4, [[A]]
; CHECK-NEXT:    cmplt $17, 2, [[C:\$[0-9]+]]
; CHECK-NEXT:    subl $17, 1, $17
; CHECK-NEXT:    beq [[C]],
entry:
  %pos = icmp sgt i32 %es, 0
  br i1 %pos, label %head, label %done

head:
  %e = phi i32 [ %es, %entry ], [ %dec, %body ]
  %n = phi i64 [ %nblock, %entry ], [ %n.next, %body ]
  %full = icmp eq i64 %n, %nmax
  br i1 %full, label %fail, label %body

body:
  %slot = getelementptr inbounds i32, ptr %tt, i64 %n
  store i32 %uc, ptr %slot, align 4
  %n.next = add nsw i64 %n, 1
  %dec = add nsw i32 %e, -1
  %more = icmp sgt i32 %e, 1
  br i1 %more, label %head, label %done

fail:
  store i32 %e, ptr %out, align 4
  ret i32 -4

done:
  %r = phi i32 [ 0, %entry ], [ %dec, %body ]
  store i32 %r, ptr %out, align 4
  ret i32 0
}

; The increment is the first instruction after the PHI and what is hoisted
; goes above it, among the instructions the PHIs were being walked by.
define i8 @first(ptr %p) nounwind {
; CHECK-LABEL: first:
; CHECK:       [[LOOP:\.LBB[0-9_]+]]:
; CHECK-NEXT:    # =>This Inner Loop Header
; CHECK-NEXT:    addq [[P:\$[0-9]+]], [[I:\$[0-9]+]], [[A:\$[0-9]+]]
; CHECK-NEXT:    addq [[I]], 1, [[I]]
; CHECK-NEXT:    stb $31, 0([[A]])
; CHECK-NEXT:    br $31, [[LOOP]]
entry:
  br label %loop

loop:
  %i = phi i64 [ %i.next, %loop ], [ 0, %entry ]
  %i.next = add i64 %i, 1
  %a = getelementptr i8, ptr %p, i64 %i.next
  store i8 0, ptr %a, align 1
  br i1 false, label %exit, label %loop

exit:
  %r = trunc i64 %i to i8
  ret i8 %r
}
