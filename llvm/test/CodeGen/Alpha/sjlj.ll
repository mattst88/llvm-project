; RUN: llc -mtriple=alpha-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mattr=+reserve-r14 -verify-machineinstrs < %s | FileCheck %s --check-prefix=FIXED
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -verify-machineinstrs < %s | FileCheck %s --check-prefix=O0
; RUN: llc -mtriple=alpha-unknown-linux-gnu -global-isel -global-isel-abort=2 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -filetype=obj -verify-machineinstrs < %s -o /dev/null

; llvm.eh.sjlj.setjmp and llvm.eh.sjlj.longjmp. The buffer holds $15, the
; address to resume at and $30.

@buf = global [5 x ptr] zeroinitializer, align 8

declare ptr @llvm.frameaddress.p0(i32)
declare ptr @llvm.stacksave.p0()
declare i32 @llvm.eh.sjlj.setjmp(ptr)
declare void @llvm.eh.sjlj.longjmp(ptr)
declare void @callee()
declare void @use(ptr)

; The jump goes through $27, where code compiled by gcc expects the address.
define void @do_longjmp(ptr %buf) nounwind {
; CHECK-LABEL: do_longjmp:
; CHECK:         ldq $27, 8($16)
; CHECK-NEXT:    ldq $15, 0($16)
; CHECK-NEXT:    ldq $30, 16($16)
; CHECK-NEXT:    jmp $31, ($27), 0
;
; O0-LABEL: do_longjmp:
; O0:         ldq $27, 8($16)
; O0-NEXT:    ldq $15, 0($16)
; O0-NEXT:    ldq $30, 16($16)
; O0-NEXT:    jmp $31, ($27), 0
  call void @llvm.eh.sjlj.longjmp(ptr %buf)
  unreachable
}

; A frame index is resolved before $15 and $30 change.
define void @longjmp_local_buffer() nounwind {
; CHECK-LABEL: longjmp_local_buffer:
; CHECK:         lituse_jsr
; CHECK:         lda $16, 0($30)
; CHECK-NEXT:    ldq $27, 8($16)
; CHECK-NEXT:    ldq $15, 0($16)
; CHECK-NEXT:    ldq $30, 16($16)
; CHECK-NEXT:    jmp $31, ($27), 0
  %buf = alloca [5 x ptr], align 8
  call void @use(ptr %buf)
  call void @llvm.eh.sjlj.longjmp(ptr %buf)
  unreachable
}

; Every callee-saved register is saved, %x is reloaded from the stack, and $29
; is reloaded at the resume point.
define i64 @do_setjmp(i64 %x) nounwind {
; CHECK-LABEL: do_setjmp:
; CHECK:         bis $31, $30, $15
; CHECK-DAG:     stq $9, {{[0-9]+}}($15)
; CHECK-DAG:     stq $14, {{[0-9]+}}($15)
; CHECK-DAG:     stt $f2, {{[0-9]+}}($15)
; CHECK-DAG:     stt $f9, {{[0-9]+}}($15)
; CHECK-DAG:     stq $16, [[X:[0-9]+]]($15)
; CHECK-DAG:     ldah [[HI:\$[0-9]+]], [[RESUME:\.LBB[0-9_]+]]($29) !gprelhigh
; CHECK-DAG:     stq $30, 16([[BUF:\$[0-9]+]])
; CHECK-DAG:     stq $15, 0([[BUF]])
; CHECK-DAG:     lda [[LO:\$[0-9]+]], [[RESUME]]([[HI]]) !gprellow
; CHECK:         stq [[LO]], 8([[BUF]])
; CHECK:         ldq $0, [[X]]($15)
; CHECK:       [[RESUME]]:
; CHECK:         br $29, 1f
; CHECK-NEXT:  1: ldgp $29, 0($29)
; CHECK-NEXT:    lda $0, 1($31)
;
; O0-LABEL: do_setjmp:
; O0:         br $29, 1f
; O0-NEXT:  1: ldgp $29, 0($29)
  %fa = call ptr @llvm.frameaddress.p0(i32 0)
  store ptr %fa, ptr @buf, align 8
  %sp = call ptr @llvm.stacksave.p0()
  store ptr %sp, ptr getelementptr inbounds ([5 x ptr], ptr @buf, i64 0, i64 2), align 8
  %r = call i32 @llvm.eh.sjlj.setjmp(ptr @buf)
  %c = icmp eq i32 %r, 0
  br i1 %c, label %direct, label %resumed

direct:
  call void @callee()
  ret i64 0

resumed:
  ret i64 %x
}

; The base pointer is $15 rounded down, as in the prologue.
define void @base_pointer(i64 %n) nounwind {
; CHECK-LABEL: base_pointer:
; CHECK:         bic $30, 63, $30
; CHECK-NEXT:    bis $31, $30, $14
; CHECK:         br $29, 1f
; CHECK-NEXT:  1: ldgp $29, 0($29)
; CHECK-NEXT:    bic $15, 63, $14
;
; FIXED-LABEL: base_pointer:
; FIXED:         bic $30, 63, $30
; FIXED-NEXT:    bis $31, $30, $13
; FIXED-NOT:     $14
; FIXED:         br $29, 1f
; FIXED-NEXT:  1: ldgp $29, 0($29)
; FIXED-NEXT:    bic $15, 63, $13
; FIXED-NOT:     $14
; FIXED:       .Lfunc_end
  %a = alloca [64 x i8], align 64
  %v = alloca i8, i64 %n, align 16
  call void @use(ptr %v)
  %r = call i32 @llvm.eh.sjlj.setjmp(ptr @buf)
  call void @use(ptr %a)
  ret void
}

define void @base_pointer_large_align(i64 %n) nounwind {
; CHECK-LABEL: base_pointer_large_align:
; CHECK:       # Block address taken
; CHECK-DAG:     1: ldgp $29, 0($29)
; CHECK-DAG:     lda $28, 0($31)
; CHECK:         ldah $28, -1($28)
; CHECK-NEXT:    and $15, $28, $14
  %a = alloca [65536 x i8], align 65536
  %v = alloca i8, i64 %n, align 16
  call void @use(ptr %v)
  %r = call i32 @llvm.eh.sjlj.setjmp(ptr @buf)
  call void @use(ptr %a)
  ret void
}
