; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,GOT,LIT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,GPREL,LIT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -mattr=+large-got < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,GPREL,POOL
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -mattr=+no-large-got < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NOOPTNONE,LIT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s --check-prefixes=CHECK,GPREL,LIT
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O0 -filetype=obj < %s \
; RUN:   | llvm-objdump -dr - | FileCheck %s --check-prefix=OBJ

; Every !literal load takes a 16-bit displacement from the object's gp, so a
; single object can hold only 8192 GOT entries, and the linker can only split
; the GOT between objects.  Unoptimized C++ calls thousands of inline functions
; that are not inlined, which is enough to overflow it.  A callee that is
; defined in this object and cannot be preempted is addressable gp-relative, so
; -mlarge-got forms its procedure value with !gprelhigh/!gprellow and gives it
; no GOT entry.  That is the default for unoptimized code: optimized code
; inlines most of these calls and keeps the literal, which the linker can
; relax into a bsr.  The callee still sets up its own gp from $27, so the call
; is correct even when the linker gives the callee a different GOT.

define linkonce_odr hidden i64 @inl(i64 %x) {
  ret i64 %x
}

declare i64 @ext(i64)

; A preemptible callee is reached through the GOT unless -mlarge-got was asked
; for explicitly (see large-got-pool.ll).

; CHECK-LABEL: f:
; GOT:        ldq $27, inl($29) !literal
; GOT:        jsr $26, ($27) !lituse_jsr
; NOOPTNONE:  ldq $27, inl($29) !literal
; NOOPTNONE:  jsr $26, ($27) !lituse_jsr
; GPREL-NOT:  !literal
; GPREL:      ldah $27, inl($29) !gprelhigh
; GPREL-NEXT: lda $27, inl($27) !gprellow
; GPREL-NEXT: jsr $26, ($27), inl
; GPREL-NEXT: ldgp $29, 0($26)
; LIT:        ldq $27, ext($29) !literal
; LIT:        jsr $26, ($27), ext !lituse_jsr
; POOL:       ldq $27, .L.alpha.got.ext($[[#]]) !gprellow
define i64 @f(i64 %x) {
  %a = call i64 @inl(i64 %x)
  %b = call i64 @ext(i64 %a)
  ret i64 %b
}

; An optnone function counts as unoptimized even at -O2, unless the GOT model
; was chosen explicitly.

; CHECK-LABEL: g:
; GOT:        ldah $27, inl($29) !gprelhigh
; GOT-NEXT:   lda $27, inl($27) !gprellow
; NOOPTNONE:  ldq $27, inl($29) !literal
; GPREL:      ldah $27, inl($29) !gprelhigh
; GPREL-NEXT: lda $27, inl($27) !gprellow
define i64 @g(i64 %x) optnone noinline {
  %a = call i64 @inl(i64 %x)
  ret i64 %a
}

; CHECK-LABEL: t:
; GOT:        ldq $27, inl($29) !literal
; GOT:        jmp $31, ($27) !lituse_jsr
; GPREL:      ldah $27, inl($29) !gprelhigh
; GPREL-NEXT: lda $27, inl($27) !gprellow
; GPREL-NEXT: jmp $31, ($27), inl
define i64 @t(i64 %x) {
  %a = tail call i64 @inl(i64 %x)
  ret i64 %a
}

; OBJ-LABEL: <f>:
; OBJ:      ldah $27, 0($29)
; OBJ-NEXT: R_ALPHA_GPRELHIGH inl
; OBJ-NEXT: lda $27, 0($27)
; OBJ-NEXT: R_ALPHA_GPRELLOW inl
; OBJ-NEXT: jsr $26, ($27)
; OBJ-NEXT: R_ALPHA_HINT inl
; OBJ-NEXT: ldah $29, 0($26)
; OBJ-NEXT: R_ALPHA_GPDISP
; OBJ:      ldq $27, 0($29)
; OBJ-NEXT: R_ALPHA_LITERAL ext
; OBJ-LABEL: <t>:
; OBJ:      R_ALPHA_GPRELHIGH inl
; OBJ-NEXT: lda $27, 0($27)
; OBJ-NEXT: R_ALPHA_GPRELLOW inl
; OBJ-NEXT: jmp $31, ($27)
; OBJ-NEXT: R_ALPHA_HINT inl
