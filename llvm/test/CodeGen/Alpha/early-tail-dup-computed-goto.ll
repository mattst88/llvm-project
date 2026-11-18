; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -stop-after=early-tailduplication < %s \
; RUN:   | FileCheck %s

; A computed-goto interpreter's dispatch is copied into each of its handlers
; before register allocation, although it has more than the predecessors and
; successors (16) that limit tail duplication there.  Left as one block until
; the copies after register allocation, it is all the allocator sees of the
; dispatch: the operand decoded for the next handler is a PHI live through
; every handler, and the jump table's address, used only in that block, is
; rematerialized there and so in every copy.  Reduced from CPython's
; _PyEval_EvalFrameDefault.

; Every handler ends in its own indirect jump, and the entry block in one.
; CHECK-LABEL: name: interp
; CHECK-COUNT-19: JMP %
; CHECK-NOT:   JMP %

@targets = constant [18 x ptr] [ptr blockaddress(@interp, %h0), ptr blockaddress(@interp, %h1), ptr blockaddress(@interp, %h2), ptr blockaddress(@interp, %h3), ptr blockaddress(@interp, %h4), ptr blockaddress(@interp, %h5), ptr blockaddress(@interp, %h6), ptr blockaddress(@interp, %h7), ptr blockaddress(@interp, %h8), ptr blockaddress(@interp, %h9), ptr blockaddress(@interp, %h10), ptr blockaddress(@interp, %h11), ptr blockaddress(@interp, %h12), ptr blockaddress(@interp, %h13), ptr blockaddress(@interp, %h14), ptr blockaddress(@interp, %h15), ptr blockaddress(@interp, %h16), ptr blockaddress(@interp, %h17)]

declare void @f(i64, i64)

define void @interp(ptr %start, ptr %sp0) {
entry:
  br label %dispatch

h0:
  %arg0 = zext i32 %oparg to i64
  call void @f(i64 %arg0, i64 0)
  %ip0 = getelementptr i16, ptr %ip, i64 1
  br label %dispatch

h1:
  %arg1 = zext i32 %oparg to i64
  call void @f(i64 %arg1, i64 1)
  %ip1 = getelementptr i16, ptr %ip, i64 2
  br label %dispatch

h2:
  %arg2 = zext i32 %oparg to i64
  call void @f(i64 %arg2, i64 2)
  %ip2 = getelementptr i16, ptr %ip, i64 3
  br label %dispatch

h3:
  %arg3 = zext i32 %oparg to i64
  call void @f(i64 %arg3, i64 3)
  %ip3 = getelementptr i16, ptr %ip, i64 1
  br label %dispatch

h4:
  %arg4 = zext i32 %oparg to i64
  call void @f(i64 %arg4, i64 4)
  %ip4 = getelementptr i16, ptr %ip, i64 2
  br label %dispatch

h5:
  %arg5 = zext i32 %oparg to i64
  call void @f(i64 %arg5, i64 5)
  %ip5 = getelementptr i16, ptr %ip, i64 3
  br label %dispatch

h6:
  %arg6 = zext i32 %oparg to i64
  call void @f(i64 %arg6, i64 6)
  %ip6 = getelementptr i16, ptr %ip, i64 1
  br label %dispatch

h7:
  %arg7 = zext i32 %oparg to i64
  call void @f(i64 %arg7, i64 7)
  %ip7 = getelementptr i16, ptr %ip, i64 2
  br label %dispatch

h8:
  %arg8 = zext i32 %oparg to i64
  call void @f(i64 %arg8, i64 8)
  %ip8 = getelementptr i16, ptr %ip, i64 3
  br label %dispatch

h9:
  %arg9 = zext i32 %oparg to i64
  call void @f(i64 %arg9, i64 9)
  %ip9 = getelementptr i16, ptr %ip, i64 1
  br label %dispatch

h10:
  %arg10 = zext i32 %oparg to i64
  call void @f(i64 %arg10, i64 10)
  %ip10 = getelementptr i16, ptr %ip, i64 2
  br label %dispatch

h11:
  %arg11 = zext i32 %oparg to i64
  call void @f(i64 %arg11, i64 11)
  %ip11 = getelementptr i16, ptr %ip, i64 3
  br label %dispatch

h12:
  %arg12 = zext i32 %oparg to i64
  call void @f(i64 %arg12, i64 12)
  %ip12 = getelementptr i16, ptr %ip, i64 1
  br label %dispatch

h13:
  %arg13 = zext i32 %oparg to i64
  call void @f(i64 %arg13, i64 13)
  %ip13 = getelementptr i16, ptr %ip, i64 2
  br label %dispatch

h14:
  %arg14 = zext i32 %oparg to i64
  call void @f(i64 %arg14, i64 14)
  %ip14 = getelementptr i16, ptr %ip, i64 3
  br label %dispatch

h15:
  %arg15 = zext i32 %oparg to i64
  call void @f(i64 %arg15, i64 15)
  %ip15 = getelementptr i16, ptr %ip, i64 1
  br label %dispatch

h16:
  %arg16 = zext i32 %oparg to i64
  call void @f(i64 %arg16, i64 16)
  %ip16 = getelementptr i16, ptr %ip, i64 2
  br label %dispatch

h17:
  %arg17 = zext i32 %oparg to i64
  call void @f(i64 %arg17, i64 17)
  %ip17 = getelementptr i16, ptr %ip, i64 3
  br label %dispatch

dispatch:
  %ip = phi ptr [ %start, %entry ], [ %ip0, %h0 ], [ %ip1, %h1 ], [ %ip2, %h2 ], [ %ip3, %h3 ], [ %ip4, %h4 ], [ %ip5, %h5 ], [ %ip6, %h6 ], [ %ip7, %h7 ], [ %ip8, %h8 ], [ %ip9, %h9 ], [ %ip10, %h10 ], [ %ip11, %h11 ], [ %ip12, %h12 ], [ %ip13, %h13 ], [ %ip14, %h14 ], [ %ip15, %h15 ], [ %ip16, %h16 ], [ %ip17, %h17 ]
  %word = load i16, ptr %ip
  %w = zext i16 %word to i32
  %opcode = and i32 %w, 255
  %oparg = lshr i32 %w, 8
  %idx = zext i32 %opcode to i64
  %slot = getelementptr [18 x ptr], ptr @targets, i64 0, i64 %idx
  %target = load ptr, ptr %slot
  indirectbr ptr %target, [label %h0, label %h1, label %h2, label %h3, label %h4, label %h5, label %h6, label %h7, label %h8, label %h9, label %h10, label %h11, label %h12, label %h13, label %h14, label %h15, label %h16, label %h17]
}
