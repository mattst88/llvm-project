; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s
;
; The ABI aligns $30 to 16 bytes.  A local that needs more is aligned by
; masking the stack pointer once the frame is allocated, so its address is
; only known at run time.  What the unwinder and the caller need at a fixed
; distance from the CFA -- the caller's $15, the callee-save slots, the varargs
; save area -- is addressed through $15, and sits at the top of the frame, above
; anything the masked stack pointer reaches.  Locals are addressed through the
; masked $30, or through $14 once a variable-sized allocation moves $30 again.

declare void @sink(ptr)
declare void @llvm.va_start(ptr)

; CHECK-LABEL: align64:
; CHECK:      lda $30, -64($30)
; CHECK:      stq $15, 56($30)
; CHECK:      bis $31, $30, $15
; CHECK:      stq $26, 48($15)
; CHECK-NEXT: bic $30, 63, $30
; CHECK:      .cfi_offset $26, -16
; CHECK:      lda $16, 0($30)
; CHECK:      jsr $26, ($27), sink
; CHECK:      ldq $26, 48($15)
; CHECK-NEXT: bis $31, $15, $30
; CHECK:      ldq $15, 56($30)
; CHECK:      lda $30, 64($30)
; CHECK-NEXT: .cfi_def_cfa_offset 0
; CHECK-NEXT: ret
define void @align64() {
  %a = alloca i8, align 64
  call void @sink(ptr %a)
  ret void
}

; The ABI's own alignment needs nothing.
; CHECK-LABEL: align16:
; CHECK-NOT:  $15
; CHECK-NOT:  bic $30
; CHECK:      ret
define void @align16() {
  %a = alloca i8, align 16
  call void @sink(ptr %a)
  ret void
}

; $14 is saved before it becomes the base pointer, and the over-aligned local
; is reached through it after the variable-sized allocation.
; CHECK-LABEL: vla:
; CHECK:      stq $14, 48($15)
; CHECK-NEXT: stq $26, 40($15)
; CHECK-NEXT: bic $30, 63, $30
; CHECK-NEXT: bis $31, $30, $14
; CHECK:      .cfi_offset $14, -16
; CHECK-NEXT: .cfi_offset $26, -24
; CHECK:      jsr $26, ($27), sink
; CHECK:      lda $16, 0($14)
; CHECK-NEXT: ldq $27, sink($29)
; CHECK:      ldq $26, 40($15)
; CHECK-NEXT: ldq $14, 48($15)
; CHECK-NEXT: bis $31, $15, $30
define void @vla(i64 %n) {
  %a = alloca i8, align 64
  %v = alloca i8, i64 %n
  call void @sink(ptr %v)
  call void @sink(ptr %a)
  ret void
}

; The fixed slots go below the varargs save area, which va_start still finds
; through $15.
; CHECK-LABEL: varargs:
; CHECK:      lda $30, -256($30)
; CHECK:      stq $15, 152($30)
; CHECK:      .cfi_offset $15, -104
; CHECK:      stq $26, 144($15)
; CHECK-NEXT: bic $30, 127, $30
; CHECK-DAG:  lda $0, 208($15)
; CHECK-DAG:  lda $16, 128($30)
; CHECK:      ldq $27, sink($29)
define void @varargs(i64 %x, ...) {
  %a = alloca i8, align 128
  %l = alloca ptr
  call void @llvm.va_start(ptr %l)
  call void @sink(ptr %a)
  ret void
}

; A mask too wide for bic's 8-bit literal is built in $28.
; CHECK-LABEL: align65536:
; CHECK:      stq $26, -16($28)
; CHECK-NEXT: lda $28, 0($31)
; CHECK-NEXT: ldah $28, -1($28)
; CHECK-NEXT: and $30, $28, $30
; CHECK:      lda $16, 0($30)
define void @align65536() {
  %a = alloca i8, align 65536
  call void @sink(ptr %a)
  ret void
}
