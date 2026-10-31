; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --name=v - | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --name=v - | FileCheck %s

; v lives in %r26, the argument register of the call to @use, which does not
; preserve it.  The call is bundled with the instruction in its delay slot, so
; its register mask is inside the bundle, not on the bundle's header; the
; location must still end at the call rather than run past it, and past the
; call to @h, to the end of the function.
;
;   28: bl use, %r2
;   2c:  ldo 7(%r0), %r25
;   30: bl h, %r2

; CHECK:      DW_AT_location
; CHECK-NEXT:   [0x{{[0-9a-f]+}}, 0x{{[0-9a-f]+}}): DW_OP_{{b?}}reg26
; CHECK-NEXT: DW_AT_name ("v")

define void @f(i32 %a) !dbg !5 {
entry:
  %v = mul i32 %a, %a, !dbg !11
    #dbg_value(i32 %v, !10, !DIExpression(), !11)
  call void @use(i32 %v, i32 7), !dbg !11
  call void @h(), !dbg !11
  ret void, !dbg !11
}
declare void @h()
declare void @use(i32, i32)
!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}
!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "PA-RISC bundled call test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "p.c", directory: "/")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!5 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 2, type: !6, scopeLine: 2, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !9)
!6 = !DISubroutineType(types: !7)
!7 = !{null, !8}
!8 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!9 = !{!10}
!10 = !DILocalVariable(name: "v", scope: !5, file: !1, line: 2, type: !8)
!11 = !DILocation(line: 2, scope: !5)
