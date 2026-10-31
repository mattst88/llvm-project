; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s --check-prefixes=CHECK,WIDE

; The delay-slot filler moves an instruction past the DBG_VALUEs that follow
; it into the slot of the branch after them, where it runs after the branch.
; A DBG_VALUE of what it writes must not describe the register before that.
;
; In @k, `copy %r3, %r26` moves into the slot of the call to @use: a is still
; in %r3, the copy's source, until the epilogue reloads %r3, rather than in
; %r26 from the call before %r26 is written.  In narrow mode the copy of a into
; %r3 is in the slot of the call to @h, and LiveDebugValues does not look inside
; a bundle for it, so a has no entry value after the reload.

; CHECK:      DW_AT_location
; CHECK-NEXT:   [0x{{0+}}, 0x{{[0-9a-f]+}}): DW_OP_reg26 R26
; CHECK-NEXT:   [0x{{[0-9a-f]+}}, 0x{{[0-9a-f]+}}): DW_OP_reg3 R3
; WIDE-NEXT:    [0x{{[0-9a-f]+}}, 0x{{[0-9a-f]+}}): DW_OP_entry_value(DW_OP_reg26 R26), DW_OP_stack_value)
; CHECK-NEXT: DW_AT_name ("a")

; In @m, narrow `ldo 1(%r3), %r26` moves into the slot of the call to @use,
; and nothing else holds b there, so b has no location rather than %r26
; before it is written.

; NARROW:      DW_TAG_variable
; NARROW-NOT:    DW_AT_location
; NARROW:        DW_AT_name ("b")

; In @d, narrow `fcpy,dbl %fr5, %fr12` moves into the slot of the call to @g:
; c is in %fr5, the copy's source, until the call, and in %fr12, which the
; call preserves, after it.

; CHECK:      DW_AT_name ("d")
; CHECK:      DW_AT_location
; CHECK-NEXT:   [0x{{[0-9a-f]+}}, 0x{{[0-9a-f]+}}): DW_OP_regx FR{{[45]}}L
; CHECK-NEXT:   [0x{{[0-9a-f]+}}, 0x{{[0-9a-f]+}}): DW_OP_regx FR12L
; CHECK:      DW_AT_name ("c")

define void @k(i32 %a) !dbg !5 {
entry:
    #dbg_value(i32 %a, !10, !DIExpression(), !11)
  call void @h(), !dbg !11
  call void @use(i32 %a), !dbg !11
  ret void, !dbg !11
}

define void @m(i32 %a) !dbg !12 {
entry:
  call void @h(), !dbg !14
  %b = add i32 %a, 1, !dbg !14
    #dbg_value(i32 %b, !13, !DIExpression(), !14)
  call void @use(i32 %b), !dbg !14
  call void @h(), !dbg !14
  ret void, !dbg !14
}

define double @d(double %c) !dbg !16 {
entry:
    #dbg_value(double %c, !19, !DIExpression(), !20)
  call void @g(double %c), !dbg !20
  ret double %c, !dbg !20
}

declare void @h()
declare void @g(double)
declare void @use(i32)

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "PA-RISC delay slot test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "p.c", directory: "/")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!5 = distinct !DISubprogram(name: "k", scope: !1, file: !1, line: 2, type: !6, scopeLine: 2, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !9)
!6 = !DISubroutineType(types: !7)
!7 = !{null, !8}
!8 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!9 = !{!10}
!10 = !DILocalVariable(name: "a", arg: 1, scope: !5, file: !1, line: 2, type: !8)
!11 = !DILocation(line: 2, scope: !5)
!12 = distinct !DISubprogram(name: "m", scope: !1, file: !1, line: 3, type: !6, scopeLine: 3, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !15)
!13 = !DILocalVariable(name: "b", scope: !12, file: !1, line: 3, type: !8)
!14 = !DILocation(line: 3, scope: !12)
!15 = !{!13}
!16 = distinct !DISubprogram(name: "d", scope: !1, file: !1, line: 4, type: !17, scopeLine: 4, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !21)
!17 = !DISubroutineType(types: !18)
!18 = !{!22, !22}
!19 = !DILocalVariable(name: "c", arg: 1, scope: !16, file: !1, line: 4, type: !22)
!20 = !DILocation(line: 4, scope: !16)
!21 = !{!19}
!22 = !DIBasicType(name: "double", size: 64, encoding: DW_ATE_float)
