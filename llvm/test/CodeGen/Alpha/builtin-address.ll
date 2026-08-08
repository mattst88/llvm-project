; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-frame-address-from-sp=0 < %s \
; RUN:   | FileCheck %s --check-prefix=FP

; __builtin_return_address(0) captures the return address, which arrives in $26.
; CHECK-LABEL: ra:
; CHECK: bis $31, $26, $0
define i64 @ra() {
  %a = call ptr @llvm.returnaddress(i32 0)
  %b = ptrtoint ptr %a to i64
  ret i64 %b
}

; __builtin_frame_address(0) is the stack pointer the function was entered with,
; the canonical frame address.  Naming it needs no frame pointer: a leaf with
; no frame answers $30 itself, and one with a frame the address just past it.
; With -alpha-frame-address-from-sp=0 it is the frame pointer instead.
; FP-LABEL: fa:
; FP: bis $31, $30, $15
; FP: bis $31, $15, $0
; CHECK-LABEL: fa:
; CHECK-NOT: $15
; CHECK: lda $0, 0($30)
; CHECK-NEXT: ret
define i64 @fa() {
  %a = call ptr @llvm.frameaddress(i32 0)
  %b = ptrtoint ptr %a to i64
  ret i64 %b
}

; CHECK-LABEL: faframe:
; CHECK-NOT: $15
; CHECK: lda $30, -[[SZ:[0-9]+]]($30)
; CHECK-NOT: $15
; CHECK: lda $0, [[SZ]]($30)
; CHECK: ret
define i64 @faframe() {
  %buf = alloca [40 x i8]
  call void @g(ptr %buf)
  %a = call ptr @llvm.frameaddress(i32 0)
  %b = ptrtoint ptr %a to i64
  ret i64 %b
}

; A dynamic alloca moves $30, so the frame is addressed from $15, which the
; prologue sets to the stack pointer after allocating the frame; the frame
; address is the same incoming stack pointer, reached from there.
; CHECK-LABEL: favla:
; CHECK: lda $30, -[[SZ:[0-9]+]]($30)
; CHECK: bis $31, $30, $15
; CHECK: lda $0, [[SZ]]($15)
define i64 @favla(i64 %n) {
  %buf = alloca i8, i64 %n
  call void @g(ptr %buf)
  %a = call ptr @llvm.frameaddress(i32 0)
  %b = ptrtoint ptr %a to i64
  ret i64 %b
}

; A frame does not record the one that called it, so no frame above this
; function's own can be named.  Answering zero needs no frame pointer.
; CHECK-LABEL: fa1:
; CHECK-NOT: $15
; CHECK: lda $0, 0($31)
define i64 @fa1() {
  %a = call ptr @llvm.frameaddress(i32 1)
  %b = ptrtoint ptr %a to i64
  ret i64 %b
}

declare ptr @llvm.returnaddress(i32)
declare ptr @llvm.frameaddress(i32)
declare void @g(ptr)
