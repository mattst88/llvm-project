; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-local-bsr=0 -mcpu=ev6 < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-local-bsr=0 -mcpu=ev6 \
; RUN:   -global-isel -global-isel-abort=1 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-local-bsr=0 -mcpu=ev6 \
; RUN:   -filetype=obj < %s | llvm-readobj -r - | FileCheck \
; RUN:   --check-prefix=RELOC %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-local-bsr=0 -mcpu=ev6 \
; RUN:   -global-isel -global-isel-abort=1 -filetype=obj < %s | llvm-readobj \
; RUN:   -r - | FileCheck --check-prefix=RELOC %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-local-bsr=0 -mcpu=ev6 \
; RUN:   -alpha-foreign-gp-sibcalls=0 < %s | FileCheck --check-prefix=OFF %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -alpha-local-bsr=0 -mcpu=ev6 \
; RUN:   -global-isel -global-isel-abort=1 -alpha-foreign-gp-sibcalls=0 < %s | \
; RUN:   FileCheck --check-prefix=OFF %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 < %s \
; RUN:   | FileCheck --check-prefix=LOCAL %s

; A direct tail call carries the same relocations a direct call does, so the
; linker can relax the GOT load and the jump into a single br: a lituse_jsr
; (addend 3) marking the jump as the literal's use, and no hint, which would
; pin the pair.  Only a callee that runs on our gp is tail-called, and such a
; callee is always dso-local, so the hint never appears on a jmp.
; RELOC:      R_ALPHA_LITERAL callee
; RELOC-NEXT: R_ALPHA_LITUSE - 0x3
; RELOC-NOT:  R_ALPHA_HINT callee

define dso_local i64 @callee(i64 %x) {
  ret i64 %x
}
define dso_local i64 @callee2(i64 %a, i64 %b) {
  %r = sub i64 %a, %b
  ret i64 %r
}

; A direct tail call loads the callee's procedure value into $27 with our still
; valid gp, then jumps; the callee returns to our caller.  A jmp leaves $26
; untouched, so the function needs no frame and no $26 save.
; CHECK-LABEL: tail_direct:
; CHECK-NOT:  stq $26
; CHECK-NOT:  lda $30
; The literal and the jump that uses it are written as a numbered pair.
; CHECK:      ldq $27, callee($29){{.*}}!literal![[N:[0-9]+]]
; CHECK-NOT:  jsr
; CHECK:      jmp $31, ($27){{[[:space:]]+}}!lituse_jsr![[N]]
define i64 @tail_direct(i64 %x) {
  %r = tail call i64 @callee(i64 %x)
  ret i64 %r
}

; An indirect callee's gp is unknowable: on return from a foreign gp our caller
; would find its own $29 gone, if the linker had deleted the reload that would
; have fixed it.  So the function says it returns on a foreign gp, with
; .prologue 2, and a GNU ld older than 2.48 keeps every caller's reload (later
; ones and lld always keep it; see musttail.ll).  The jump then
; saves the frame and the return, which is what makes an allocator wrapper
; that calls through its hook cheap.  Without -alpha-foreign-gp-sibcalls the
; call stays a call.
; CHECK-LABEL: tail_indirect:
; CHECK:      .prologue 2
; CHECK-NOT:  stq $26
; CHECK:      jmp $31, ($27), 0
; CHECK-NOT:  ret
; OFF-LABEL:  tail_indirect:
; OFF:        .prologue 1
; OFF:        jsr $26, ($27)
; OFF:        ret
define i64 @tail_indirect(ptr %fp, i64 %x) {
  %r = tail call i64 %fp(i64 %x)
  ret i64 %r
}

; A return that merges values is duplicated into the calling block before
; selection.  The function has to be marked the same whichever form a caller
; elsewhere in the module saw it in, so the merging form counts too.
; CHECK-LABEL: tail_indirect_merged:
; CHECK:      .prologue 2
; CHECK:      jmp $31, ($27), 0
define i64 @tail_indirect_merged(ptr %fp, i64 %x, i1 %c) {
entry:
  br i1 %c, label %call, label %done
call:
  %r = tail call i64 %fp(i64 %x)
  br label %done
done:
  %v = phi i64 [ %r, %call ], [ 0, %entry ]
  ret i64 %v
}

; The same with the lifetime.end of a local between the merge and the return,
; which return duplication steps over.  The caller comes first in the module, so
; its prologue is built before CodeGenPrepare has run on the callee, while its
; .prologue is printed after.  Both have to see the jump: a .prologue 2 over an
; adjacent ldgp pair would still look to the linker like the standard gp load,
; and with -alpha-local-bsr no caller may reach the callee with a bsr that
; keeps its gp.
; CHECK-LABEL: calls_merged_lifetime:
; CHECK:      .prologue 2
; CHECK:      ldah $29, 0($27){{.*}}!gpdisp
; CHECK-NEXT: unop
; CHECK:      jmp $31, ($27)
; LOCAL-LABEL: calls_merged_lifetime:
; LOCAL:       .prologue 2
; LOCAL-NOT:   bsr
; LOCAL:       jmp $31, ($27)
; LOCAL-LABEL: tail_indirect_merged_lifetime:
; CHECK-LABEL: tail_indirect_merged_lifetime:
; CHECK:      .prologue 2
; CHECK:      jmp $31, ($27), 0
define i64 @calls_merged_lifetime(ptr %fp, i64 %x) {
  %r = tail call i64 @tail_indirect_merged_lifetime(ptr %fp, i64 %x, i1 true)
  ret i64 %r
}
define internal i64 @tail_indirect_merged_lifetime(ptr %fp, i64 %x, i1 %c) noinline {
entry:
  %slot = alloca i64
  call void @llvm.lifetime.start.p0(ptr %slot)
  store volatile i64 %x, ptr %slot
  br i1 %c, label %call, label %done
call:
  %r = tail call i64 %fp(i64 %x)
  br label %done
done:
  %v = phi i64 [ %r, %call ], [ 0, %entry ]
  call void @llvm.lifetime.end.p0(ptr %slot)
  ret i64 %v
}

; A call whose result is still worked on is not a tail call, and does not mark
; the function.
; CHECK-LABEL: tail_indirect_not_last:
; CHECK-NOT:  .prologue 2
; CHECK:      jsr $26, ($27)
; CHECK:      ret
define i64 @tail_indirect_not_last(ptr %fp, i64 %x) {
  %r = tail call i64 %fp(i64 %x)
  %s = add i64 %r, 1
  ret i64 %s
}

; A callee that is only declared here is defined in some other translation
; unit, which the linker may put in a gp region of its own.  The same: a tail
; jump from a function that says so.
; CHECK-LABEL: tail_external:
; CHECK:      .prologue 2
; CHECK:      ldq $27, external_callee($29){{.*}}!literal![[M:[0-9]+]]
; CHECK-NEXT: jmp $31, ($27){{[[:space:]]+}}!lituse_jsr![[M]]
; CHECK-NOT:  ret
; OFF-LABEL:  tail_external:
; OFF:        ldq $27, external_callee($29){{.*}}!literal![[M:[0-9]+]]
; OFF:        jsr $26, ($27){{[[:space:]]+}}!lituse_jsr![[M]]
; OFF-NEXT:   ldgp $29, 0($26)
; OFF:        ret
declare dso_local i64 @external_callee(i64)
define i64 @tail_external(i64 %x) {
  %r = tail call i64 @external_callee(i64 %x)
  ret i64 %r
}

; The libm entry point behind a floating-point intrinsic is the same case, and
; the one that mattered: `return cos(x)' is the shape of every thin wrapper in
; a C library.  The callee is an ExternalSymbol with no GlobalValue to ask, and
; at run time it is the shared libm's, with libm's gp.  An intrinsic is not a
; call in the IR, so nothing marks the function as returning on a foreign gp,
; and the call stays a call.
; CHECK-LABEL: tail_libcall:
; CHECK-NOT:  jmp $31, ($27)
; CHECK:      jsr $26, ($27), cos
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK:      ret
define double @tail_libcall(double %x) {
  %r = tail call double @llvm.cos.f64(double %x)
  ret double %r
}

; A definition that can be interposed is replaced at run time by whichever DSO
; wins, so it is not ours to assume a gp for either.  The jump keeps the hint
; the call would have had.
; CHECK-LABEL: tail_interposable:
; CHECK:      .prologue 2
; CHECK:      jmp $31, ($27), interposable
; CHECK-NOT:  ret
; OFF-LABEL:  tail_interposable:
; OFF:        jsr $26, ($27), interposable
; OFF:        ret
define i64 @interposable(i64 %x) {
  ret i64 %x
}
define i64 @tail_interposable(i64 %x) {
  %r = tail call i64 @interposable(i64 %x)
  ret i64 %r
}

; Passing two register arguments through a tail call is still a jump.
; CHECK-LABEL: tail_two:
; CHECK-NOT:  jsr
; CHECK:      jmp $31, ($27){{[[:space:]]+}}!lituse_jsr
define i64 @tail_two(i64 %a, i64 %b) {
  %r = tail call i64 @callee2(i64 %b, i64 %a)
  ret i64 %r
}

; A call whose result is used before returning is not in tail position and keeps
; the jsr and gp reload.
; CHECK-LABEL: not_tail:
; CHECK:      jsr $26, ($27)
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK:      ret
define i64 @not_tail(i64 %x) {
  %r = call i64 @callee(i64 %x)
  %s = add i64 %r, 1
  ret i64 %s
}

; A byval argument is a copy the caller made in its own frame and passes by
; address.  The epilogue runs before the jump, so tail-calling would leave the
; callee reading memory below the stack pointer.  Keep the jsr.
; CHECK-LABEL: tail_byval:
; CHECK:      jsr $26, ($27)
; CHECK-NOT:  jmp $31, ($27), 0
; CHECK:      ret
define dso_local void @callee_byval(ptr byval(fp128) align 16 %x) {
  ret void
}
define void @tail_byval(ptr byval(fp128) align 16 %x) {
  tail call void @callee_byval(ptr byval(fp128) align 16 %x)
  ret void
}

; fastcc is the C convention on Alpha, so the two can tail-call each other: a
; C wrapper around a local (hence fastcc) function jumps to it.
; CHECK-LABEL: fastcc_to_c:
; CHECK-NOT:  jsr
; CHECK:      jmp $31, ($27)
define fastcc void @fastcc_to_c() {
  tail call void @c_callee()
  ret void
}
; CHECK-LABEL: c_to_fastcc:
; CHECK-NOT:  jsr
; CHECK:      jmp $31, ($27)
define void @c_to_fastcc() {
  tail call fastcc void @fastcc_callee()
  ret void
}

define dso_local void @c_callee() {
  ret void
}
define internal fastcc void @fastcc_callee() {
  call void asm sideeffect "", ""()
  ret void
}
