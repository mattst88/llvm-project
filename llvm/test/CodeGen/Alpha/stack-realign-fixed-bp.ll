; RUN: llc -mtriple=alpha-unknown-linux-gnu -mattr=+reserve-r14 < %s \
; RUN:   | FileCheck %s --check-prefix=R13
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel \
; RUN:   -global-isel-abort=1 -mattr=+reserve-r14 < %s \
; RUN:   | FileCheck %s --check-prefix=R13
; RUN: llc -mtriple=alpha-unknown-linux-gnu \
; RUN:   -mattr=+reserve-r14,+reserve-r13,+reserve-r12 < %s \
; RUN:   | FileCheck %s --check-prefix=R11
; RUN: not llc -mtriple=alpha-unknown-linux-gnu \
; RUN:   -mattr=+reserve-r9,+reserve-r10,+reserve-r11,+reserve-r12,+reserve-r13,+reserve-r14 \
; RUN:   < %s 2>&1 | FileCheck %s --check-prefix=NONE

; A realigned frame with a variable-sized allocation needs a base pointer, which
; is $14 unless -ffixed-$14 gave $14 to the user, whose register variable may
; read it in this very function.  The base pointer is then the next callee-saved
; register down.

; R13-LABEL: vla:
; R13-NOT:   $14
; R13:       stq $13, {{[0-9]+}}($15)
; R13-NOT:   $14
; R13:       bis $31, $30, $13
; R13-NOT:   $14
; R13:       lda $16, {{[0-9]+}}($13)
; R13-NOT:   $14
; R13:       bis $31, $14, $0
; R13-NOT:   $14
; R13:       ldq $13, {{[0-9]+}}($15)
; R13-NOT:   $14
; R13:       ret

; R11-LABEL: vla:
; R11:       bis $31, $30, $11
; R11:       lda $16, {{[0-9]+}}($11)

; NONE: needs one of $9-$14 not reserved with -ffixed

define i64 @vla(i64 %n) {
  %a = alloca i8, align 64
  %v = alloca i8, i64 %n
  call void @sink(ptr %v)
  call void @sink(ptr %a)
  %r = call i64 @llvm.read_register.i64(metadata !0)
  ret i64 %r
}

declare void @sink(ptr)
declare i64 @llvm.read_register.i64(metadata)

!0 = !{!"$14"}
