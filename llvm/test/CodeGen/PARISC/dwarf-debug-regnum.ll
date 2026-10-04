; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu < %s \
; RUN:   | FileCheck %s --check-prefix=WIDE

; gcc numbers the floating-point registers one way in unwind information and
; another in debug information (DWARF_FRAME_REGNUM and DEBUGGER_REGNO in
; gcc/config/pa/pa{32,64}-regs.h).  In debug information %frNL is 64 + 2*N in
; both ABIs: the argument %a arrives in %fr5 (74) in the 32-bit ABI and in %fr4
; (72) in the wide one, and lives in the callee-saved %fr12 (88) across the
; call.  The .cfi_offset for that same %fr12 keeps the CFA column numbering,
; 48 and 40.  dwarf-fp-regnum.ll checks the CFA columns on their own.

declare void @ext(double)

define double @f(double %a) nounwind uwtable !dbg !5 {
; CHECK-LABEL: f:
; CHECK:         .cfi_offset 48,
; WIDE-LABEL:  f:
; WIDE:          .cfi_offset 40,
entry:
    #dbg_value(double %a, !10, !DIExpression(), !11)
  tail call void @ext(double %a), !dbg !11
  ret double %a, !dbg !11
}

; CHECK:         .byte 144 {{.*}} DW_OP_regx
; CHECK-NEXT:    .byte 74
; CHECK:         .byte 144 {{.*}} DW_OP_regx
; CHECK-NEXT:    .byte 88
; WIDE:          .byte 144 {{.*}} DW_OP_regx
; WIDE-NEXT:     .byte 72
; WIDE:          .byte 144 {{.*}} DW_OP_regx
; WIDE-NEXT:     .byte 88

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, isOptimized: true, emissionKind: FullDebug)
!1 = !DIFile(filename: "dr.c", directory: "/")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!5 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 2, type: !6, scopeLine: 2, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !9)
!6 = !DISubroutineType(types: !7)
!7 = !{!8, !8}
!8 = !DIBasicType(name: "double", size: 64, encoding: DW_ATE_float)
!9 = !{!10}
!10 = !DILocalVariable(name: "a", arg: 1, scope: !5, file: !1, line: 2, type: !8)
!11 = !DILocation(line: 2, scope: !5)
