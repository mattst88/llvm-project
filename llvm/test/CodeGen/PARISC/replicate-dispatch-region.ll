; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s

; The interpreter loop of replicate-dispatch.ll with a hook of several
; blocks, as Lua's becomes when LTO inlines luaG_traceexec into luaV_execute:
; the hook counts down and calls a function that does not return when the
; count runs out, and otherwise traces.  The hook is entered only from the
; fetch and rejoins the switch through one block, so each handler still
; gets its own dispatch, and the hook keeps the original.

; CHECK-LABEL: run:
; CHECK-COUNT-17: bv,n %r0(%r{{[0-9]+}})
; CHECK-NOT:   bv,n
; CHECK:       .size run,

@hook = external local_unnamed_addr global i32, align 4
@count = external local_unnamed_addr global i32, align 4

define i64 @run(ptr nofree noundef readonly captures(none) %pc, ptr noundef %r) {
entry:
  br label %for.cond

for.cond:
  %pc.addr.0 = phi ptr [ %pc, %entry ], [ %pc.addr.0.be, %for.cond.backedge ]
  %incdec.ptr = getelementptr inbounds nuw i8, ptr %pc.addr.0, i64 1
  %0 = load i8, ptr %pc.addr.0, align 1
  %conv = zext i8 %0 to i32
  %1 = load i32, ptr @hook, align 4
  %tobool.not = icmp eq i32 %1, 0
  br i1 %tobool.not, label %if.end, label %if.then

if.then:
  %n = load i32, ptr @count, align 4
  %n1 = add nsw i32 %n, -1
  store i32 %n1, ptr @count, align 4
  %done = icmp eq i32 %n1, 0
  br i1 %done, label %throw, label %trace

throw:
  tail call void @boom()
  unreachable

trace:
  tail call void @trace()
  br label %if.end

if.end:
  %shr = lshr i32 %conv, 4
  %idxprom = zext nneg i32 %shr to i64
  %arrayidx = getelementptr inbounds nuw [8 x i8], ptr %r, i64 %idxprom
  %and = and i32 %conv, 15
  switch i32 %and, label %default.unreachable41 [
    i32 0, label %sw.bb
    i32 1, label %sw.bb1
    i32 2, label %sw.bb3
    i32 3, label %sw.bb4
    i32 4, label %sw.bb5
    i32 5, label %sw.bb6
    i32 6, label %sw.bb7
    i32 7, label %sw.bb8
    i32 8, label %sw.bb9
    i32 9, label %sw.bb10
    i32 10, label %sw.bb11
    i32 11, label %sw.bb12
    i32 12, label %sw.bb13
    i32 13, label %sw.bb14
    i32 14, label %sw.bb15
    i32 15, label %return
  ]

sw.bb:
  tail call void @f0(ptr noundef %arrayidx)
  br label %for.cond.backedge

for.cond.backedge:
  %pc.addr.0.be = phi ptr [ %incdec.ptr, %sw.bb15 ], [ %incdec.ptr, %sw.bb ], [ %incdec.ptr2, %sw.bb1 ], [ %incdec.ptr, %sw.bb3 ], [ %incdec.ptr, %sw.bb4 ], [ %incdec.ptr, %sw.bb5 ], [ %incdec.ptr, %sw.bb6 ], [ %incdec.ptr, %sw.bb7 ], [ %incdec.ptr, %sw.bb8 ], [ %incdec.ptr, %sw.bb9 ], [ %incdec.ptr, %sw.bb10 ], [ %incdec.ptr, %sw.bb11 ], [ %incdec.ptr, %sw.bb12 ], [ %incdec.ptr, %sw.bb13 ], [ %incdec.ptr, %sw.bb14 ]
  br label %for.cond

sw.bb1:
  tail call void @f1(ptr noundef %arrayidx)
  %incdec.ptr2 = getelementptr inbounds nuw i8, ptr %pc.addr.0, i64 2
  br label %for.cond.backedge

sw.bb3:
  tail call void @f2(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb4:
  tail call void @f3(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb5:
  tail call void @f4(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb6:
  tail call void @f5(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb7:
  tail call void @f6(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb8:
  tail call void @f7(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb9:
  tail call void @f8(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb10:
  tail call void @f9(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb11:
  tail call void @f10(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb12:
  tail call void @f11(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb13:
  tail call void @f12(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb14:
  tail call void @f13(ptr noundef %arrayidx)
  br label %for.cond.backedge

sw.bb15:
  tail call void @f14(ptr noundef %arrayidx)
  br label %for.cond.backedge

default.unreachable41:
  unreachable

return:
  %2 = load i64, ptr %arrayidx, align 8
  ret i64 %2
}

declare void @trace() local_unnamed_addr

declare void @boom() local_unnamed_addr noreturn

declare void @f0(ptr noundef) local_unnamed_addr

declare void @f1(ptr noundef) local_unnamed_addr

declare void @f2(ptr noundef) local_unnamed_addr

declare void @f3(ptr noundef) local_unnamed_addr

declare void @f4(ptr noundef) local_unnamed_addr

declare void @f5(ptr noundef) local_unnamed_addr

declare void @f6(ptr noundef) local_unnamed_addr

declare void @f7(ptr noundef) local_unnamed_addr

declare void @f8(ptr noundef) local_unnamed_addr

declare void @f9(ptr noundef) local_unnamed_addr

declare void @f10(ptr noundef) local_unnamed_addr

declare void @f11(ptr noundef) local_unnamed_addr

declare void @f12(ptr noundef) local_unnamed_addr

declare void @f13(ptr noundef) local_unnamed_addr

declare void @f14(ptr noundef) local_unnamed_addr

