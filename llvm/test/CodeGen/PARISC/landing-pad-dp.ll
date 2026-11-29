; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=STATIC
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -relocation-model=pic \
; RUN:   -filetype=obj < %s | llvm-readobj -r - | FileCheck %s --check-prefix=OBJ
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE

; The unwinder enters a landing pad with its own %r19, not the module's, and
; the restore after the call that threw never runs; the landing pad copies
; %r19 back from the callee-saved register holding the value the function was
; entered with, as gcc's do, which the unwinder has restored; the pad's first
; call takes its argument in the delay slot.  The unwinder calls the personality
; routine through the pointer in DW.ref.__gxx_personality_v0, and a PA-RISC
; function pointer is a plabel, so the word is P%; gcc reaches it and the LSDA
; pc-relatively in every relocation model.
;
; An executable has no linkage register to restore: it reaches its DLT through
; %dp, and %r19 is an ordinary caller-saved register there.
;
; The wide ABI's linkage register is %dp, and gcc's pads begin by copying it
; back the same way (`copy %r5,%r27`), before anything can read it.

declare void @g()
declare i32 @__gxx_personality_v0(...)
declare ptr @__cxa_begin_catch(ptr)
declare void @__cxa_end_catch()
declare void @use(ptr)

; STATIC-LABEL: f:
; STATIC-NOT:    %r19
; STATIC:      %lpad
; STATIC-NEXT: .Ltmp{{[0-9]+}}:
; STATIC-NEXT:   bl __cxa_begin_catch, %r2
; STATIC-NEXT:   copy %r20, %r26
; CHECK-LABEL: f:
; CHECK:         .cfi_personality 155, DW.ref.__gxx_personality_v0
; CHECK-NEXT:    .cfi_lsda 27, .Lexception0
; CHECK:         stw %r19, -32(%r30)
; CHECK:       %lpad
; CHECK-NEXT:  .Ltmp{{[0-9]+}}:
; CHECK-NEXT:    ldw -{{[0-9]+}}(%r{{[0-9]+}}), %r19
; CHECK-NEXT:    bl __cxa_begin_catch, %r2
; CHECK-NEXT:    copy %r20, %r26
;
; WIDE-LABEL: f:
; WIDE:         copy %r27, [[R:%r[0-9]+]]
; WIDE:       %lpad
; WIDE-NEXT:  .Ltmp{{[0-9]+}}:
; WIDE-NEXT:    copy [[R]], %r27
define void @f() personality ptr @__gxx_personality_v0 {
entry:
  invoke void @g() to label %ok unwind label %lpad
ok:
  ret void
lpad:
  %lp = landingpad { ptr, i32 } catch ptr null
  %e = extractvalue { ptr, i32 } %lp, 0
  %c = call ptr @__cxa_begin_catch(ptr %e)
  call void @__cxa_end_catch()
  ret void
}

; CHECK-LABEL: dyn:
; CHECK:         ldo 128(%r30), %r30
; CHECK:         ldo -128(%r30), %r3
; CHECK:       %lpad
; CHECK-NEXT:  .Ltmp{{[0-9]+}}:
; CHECK-NEXT:    ldw -{{[0-9]+}}(%r{{[0-9]+}}), %r19
; CHECK-NEXT:    bl __cxa_begin_catch, %r2
; CHECK-NEXT:    copy %r20, %r26
;
; WIDE-LABEL: dyn:
; WIDE:         copy %r27, [[R:%r[0-9]+]]
; WIDE:       %lpad
; WIDE-NEXT:  .Ltmp{{[0-9]+}}:
; WIDE-NEXT:    copy [[R]], %r27
define void @dyn(i32 %n) personality ptr @__gxx_personality_v0 {
entry:
  %a = alloca i8, i32 %n
  invoke void @use(ptr %a) to label %ok unwind label %lpad
ok:
  ret void
lpad:
  %lp = landingpad { ptr, i32 } catch ptr null
  %e = extractvalue { ptr, i32 } %lp, 0
  %c = call ptr @__cxa_begin_catch(ptr %e)
  call void @__cxa_end_catch()
  ret void
}

; CHECK-LABEL: DW.ref.__gxx_personality_v0:
; CHECK-NEXT:    .long P%__gxx_personality_v0

; OBJ:      Section ({{[0-9]+}}) .rela.data.DW.ref.__gxx_personality_v0 {
; OBJ-NEXT:   0x0 R_PARISC_PLABEL32 __gxx_personality_v0 0x0
