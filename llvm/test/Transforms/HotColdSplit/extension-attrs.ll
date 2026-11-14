; RUN: opt -S -passes=hotcoldsplit -hotcoldsplit-threshold=-1 < %s | FileCheck %s

; An input that is an argument of the original function keeps the extension
; attribute it carries there, on the outlined function's parameter and on the
; call.  An input that is not an argument gets none.

declare void @sink(i32, i32, i32, i32)
declare void @cold() cold

; CHECK-LABEL: define void @f(
; CHECK: call void @f.cold.1(i32 signext %s, i32 zeroext %z, i32 noext %n, i32 %x)
define void @f(i1 %c, i32 signext %s, i32 zeroext %z, i32 noext %n, ptr %p) {
entry:
  %x = load i32, ptr %p
  br i1 %c, label %if.then, label %if.end

if.then:
  call void @cold()
  call void @sink(i32 %s, i32 %z, i32 %n, i32 %x)
  br label %if.end

if.end:
  ret void
}

; CHECK: define internal void @f.cold.1(i32 signext %s, i32 zeroext %z, i32 noext %n, i32 %x)
