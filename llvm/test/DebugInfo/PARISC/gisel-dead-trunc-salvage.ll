; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O0 -global-isel \
; RUN:   -stop-after=legalizer %s -o - | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel \
; RUN:   -stop-after=legalizer %s -o - | FileCheck %s

; An int parameter arrives in all of %r26 and is truncated from it.  When the
; legalizer combines away the trunc's last user, it erases the trunc as dead;
; the parameter's DBG_VALUE must then describe the truncation of %r26's copy,
; not a register with no definition.

; CHECK-LABEL: name: f
; CHECK:      [[R26:%[0-9]+]]:_(s64) = COPY $r26
; CHECK-NOT:  G_TRUNC
; CHECK:      DBG_VALUE [[R26]](s64), $noreg, ![[N:[0-9]+]], !DIExpression(DW_OP_LLVM_convert, 64, DW_ATE_unsigned, DW_OP_LLVM_convert, 32, DW_ATE_unsigned, DW_OP_stack_value)
; CHECK-NOT:  DBG_VALUE %{{[0-9]+}}(s32), $noreg, ![[N]]
; CHECK:      $r28 = COPY

define i64 @f(i32 %n) !dbg !5 {
    #dbg_value(i32 %n, !10, !DIExpression(), !11)
  %z = zext i32 %n to i64, !dbg !11
  ret i64 %z, !dbg !11
}

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!3, !4}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "clang", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "t.c", directory: "/")
!3 = !{i32 7, !"Dwarf Version", i32 5}
!4 = !{i32 2, !"Debug Info Version", i32 3}
!5 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 1, type: !6, scopeLine: 1, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !9)
!6 = !DISubroutineType(types: !7)
!7 = !{!8, !12}
!8 = !DIBasicType(name: "long", size: 64, encoding: DW_ATE_signed)
!9 = !{!10}
!10 = !DILocalVariable(name: "n", arg: 1, scope: !5, file: !1, line: 1, type: !12)
!11 = !DILocation(line: 1, column: 1, scope: !5)
!12 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
