; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info --debug-frame - 2>&1 | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info --debug-frame - 2>&1 \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --verify - | FileCheck %s --check-prefix=VERIFY

; A relocatable object's debug information reaches its strings and addresses
; through relocations: R_PARISC_DIR32 and R_PARISC_SECREL32 in both ABIs,
; R_PARISC_DIR64 in the wide one, and R_PARISC_PCREL32 in .eh_frame.  A wide
; object was taken for a 32-bit hppa one, which has no resolver for a 64-bit
; ELF file, so none was applied and llvm-dwarfdump crashed reading the
; string offsets.

; CHECK-NOT:   failed to compute relocation
; WIDE:        file format elf64-hppa
; CHECK:       DW_TAG_compile_unit
; CHECK:         DW_AT_producer ("PA-RISC relocation test")
; CHECK:         DW_AT_name ("dr.c")
; CHECK:         DW_AT_low_pc (0x00000000{{(00000000)?}})
; CHECK:       DW_TAG_subprogram
; CHECK:         DW_AT_name ("f")
; CHECK-NOT:   failed to compute relocation

; VERIFY:      No errors.

declare void @ext(double)

define double @f(double %a) nounwind uwtable !dbg !5 {
entry:
    #dbg_value(double %a, !10, !DIExpression(), !11)
  tail call void @ext(double %a), !dbg !11
  ret double %a, !dbg !11
}

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "PA-RISC relocation test", isOptimized: true, emissionKind: FullDebug)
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
