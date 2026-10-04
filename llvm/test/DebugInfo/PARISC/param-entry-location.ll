; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s --check-prefixes=CHECK,R3
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s --check-prefixes=CHECK,R3
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s --check-prefixes=CHECK,R3
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s

; A function that calls keeps the linkage register it was entered with (%r19,
; or %dp in the wide ABI) in a callee-saved register, copied there in the
; entry block.  The copy goes after the arguments' own copies: ahead of them
; it would also come ahead of their DBG_VALUEs, and every parameter's location
; would start after it rather than at the function's first instruction, where
; a debugger stops on entry.  GlobalISel, like the SelectionDAG, also
; describes a parameter by the register it arrives in; on hppa64 the int is
; truncated from all of %r26, and then described as the low word of %r3.

; CHECK:       DW_TAG_formal_parameter
; CHECK-NEXT:    DW_AT_location
; CHECK-NEXT:      [0x{{0+}}, 0x{{[0-9a-f]+}}): DW_OP_reg26 R26
; R3-NEXT:         [0x{{[0-9a-f]+}}, 0x{{[0-9a-f]+}}): DW_OP_reg3 R3

define i32 @f(i32 %a) !dbg !5 {
entry:
    #dbg_value(i32 %a, !10, !DIExpression(), !11)
  call void @g(), !dbg !12
  call void @g(), !dbg !13
  ret i32 %a, !dbg !14
}

declare void @g()

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "PA-RISC parameter location test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "p.c", directory: "/")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!5 = distinct !DISubprogram(name: "f", scope: !1, file: !1, line: 2, type: !6, scopeLine: 2, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !9)
!6 = !DISubroutineType(types: !7)
!7 = !{!8, !8}
!8 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!9 = !{!10}
!10 = !DILocalVariable(name: "a", arg: 1, scope: !5, file: !1, line: 2, type: !8)
!11 = !DILocation(line: 0, scope: !5)
!12 = !DILocation(line: 3, scope: !5)
!13 = !DILocation(line: 4, scope: !5)
!14 = !DILocation(line: 5, scope: !5)
