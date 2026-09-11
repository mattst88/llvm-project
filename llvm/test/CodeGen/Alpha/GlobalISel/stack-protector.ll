; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:     < %s | FileCheck %s
;
; Alpha does not use LOAD_STACK_GUARD, so llvm.stackguard has to be translated
; into a volatile load of __stack_chk_guard. Translating it into a
; LOAD_STACK_GUARD instead asks for getPointerRegClass(), which Alpha does not
; implement.

declare void @use(ptr)

define i32 @sspstrong(i32 %n) sspstrong {
; CHECK-LABEL: sspstrong:
; CHECK:         ldq $[[GUARD:[0-9]+]], __stack_chk_guard($29)		!literal
; CHECK:         ldq $[[VAL:[0-9]+]], 0($[[GUARD]])
; CHECK:         stq $[[VAL]], 0($
; CHECK:         cmpeq
; CHECK:         jsr $26, ($27), __stack_chk_fail
  %buf = alloca [64 x i8], align 1
  call void @use(ptr %buf)
  %v = load i8, ptr %buf
  %r = sext i8 %v to i32
  ret i32 %r
}

declare ptr @llvm.stackguard()

define ptr @stackguard_intrinsic() {
; CHECK-LABEL: stackguard_intrinsic:
; CHECK:         ldq $[[G:[0-9]+]], __stack_chk_guard($29)		!literal
; CHECK:         ldq $0, 0($[[G]])
  %g = call ptr @llvm.stackguard()
  ret ptr %g
}
