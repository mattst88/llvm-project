; REQUIRES: alpha-registered-target
; Tests when Alpha turns a symmetric transfer into a musttail call.
; The resume function is reached through a pointer in the coroutine frame, so
; the callee may have its own global pointer.  A tail jump to it leaves that
; value in $29 for our caller, which reloads $29 after every call unless
; -msmall-text or -msmall-data promised one gp for the whole program.  Without
; those, instruction selection accepts the tail jump, and so must CoroSplit, or
; a coroutine loop grows the stack without bound.  With them, a musttail call
; it refuses is a fatal error, so CoroSplit returns to the ramp function instead.
; RUN: opt < %s -passes='cgscc(coro-split),simplifycfg,early-cse' -S \
; RUN:     -mtriple=alpha-unknown-linux-gnu | FileCheck %s
; RUN: opt < %s -passes='cgscc(coro-split),simplifycfg,early-cse' -S \
; RUN:     -mtriple=alpha-unknown-linux-gnu -mattr=+small-data \
; RUN:     | FileCheck %s --check-prefix=NOMUST
; RUN: opt < %s -passes='cgscc(coro-split),simplifycfg,early-cse' -S \
; RUN:     -mtriple=alpha-unknown-linux-gnu -mattr=+small-text \
; RUN:     | FileCheck %s --check-prefix=NOMUST

define void @f() #0 {
entry:
  %id = call token @llvm.coro.id(i32 0, ptr null, ptr @f, ptr null)
  %alloc = call ptr @malloc(i64 16) #3
  %vFrame = call noalias nonnull ptr @llvm.coro.begin(token %id, ptr %alloc)

  %save = call token @llvm.coro.save(ptr null)
  %addr1 = call ptr @llvm.coro.subfn.addr(ptr null, i8 0)
  call void %addr1(ptr null)

  %suspend = call i8 @llvm.coro.suspend(token %save, i1 false)
  switch i8 %suspend, label %exit [
    i8 0, label %await.ready
    i8 1, label %exit
  ]
await.ready:
  %save2 = call token @llvm.coro.save(ptr null)
  call void @llvm.coro.await.suspend.handle(ptr null, ptr null, ptr @await_suspend_function)

  %suspend2 = call i8 @llvm.coro.suspend(token %save2, i1 false)
  switch i8 %suspend2, label %exit [
    i8 0, label %exit
    i8 1, label %exit
  ]
exit:
  call void @llvm.coro.end(ptr null, i1 false, token none)
  ret void
}

; As on other targets, the initial call in the ramp function stays an ordinary
; call; only the transfers in the split functions become musttail.
; CHECK-LABEL: @f(
; CHECK: %[[addr1:.+]] = call ptr @llvm.coro.subfn.addr(ptr null, i8 0)
; CHECK-NOT: musttail call void %[[addr1]](ptr null)
; CHECK-LABEL: @f.resume(
; CHECK: %[[addr2:.+]] = call ptr @llvm.coro.subfn.addr
; CHECK-NEXT: musttail call void %[[addr2]]

; NOMUST-LABEL: @f(
; NOMUST: %[[addr1:.+]] = call ptr @llvm.coro.subfn.addr(ptr null, i8 0)
; NOMUST-NOT: musttail call void %[[addr1]](ptr null)
; NOMUST-LABEL: @f.resume(
; NOMUST: %[[addr2:.+]] = call ptr @llvm.coro.subfn.addr
; NOMUST-NOT: musttail


declare token @llvm.coro.id(i32, ptr readnone, ptr nocapture readonly, ptr) #1
declare i1 @llvm.coro.alloc(token) #2
declare i64 @llvm.coro.size.i64() #3
declare ptr @llvm.coro.begin(token, ptr writeonly) #2
declare token @llvm.coro.save(ptr) #2
declare ptr @llvm.coro.frame() #3
declare i8 @llvm.coro.suspend(token, i1) #2
declare ptr @llvm.coro.free(token, ptr nocapture readonly) #1
declare void @llvm.coro.end(ptr, i1, token) #2
declare ptr @llvm.coro.subfn.addr(ptr nocapture readonly, i8) #1
declare ptr @malloc(i64)
declare ptr @await_suspend_function(ptr %awaiter, ptr %hdl)

attributes #0 = { presplitcoroutine }
attributes #1 = { argmemonly nounwind readonly }
attributes #2 = { nounwind }
attributes #3 = { nounwind readnone }
