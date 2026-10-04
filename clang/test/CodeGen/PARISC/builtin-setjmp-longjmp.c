// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// PA-RISC advertises hasSjLjLowering(), so __builtin_setjmp / __builtin_longjmp
// are accepted and lower to the llvm.eh.sjlj.* intrinsics.  For this (non-
// SystemZ) target the frontend also fills buf[0] with the frame address and
// buf[2] with the stack pointer before the setjmp.

void *buf[5];

// CHECK-LABEL: define dso_local i32 @sj(
// CHECK:         call ptr @llvm.frameaddress.p0(i32 0)
// CHECK:         call ptr @llvm.stacksave.p0()
// CHECK:         [[R:%.*]] = call i32 @llvm.eh.sjlj.setjmp(ptr @buf)
// CHECK:         ret i32 [[R]]
int sj(void) {
  return __builtin_setjmp(buf);
}

// CHECK-LABEL: define dso_local void @lj(
// CHECK:         call void @llvm.eh.sjlj.longjmp(ptr @buf)
// CHECK-NEXT:    unreachable
void lj(void) {
  __builtin_longjmp(buf, 1);
}
