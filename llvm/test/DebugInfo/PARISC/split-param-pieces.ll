; RUN: llc -mtriple=hppa-unknown-linux-gnu -stop-after=finalize-isel < %s \
; RUN:   | FileCheck %s --check-prefix=MIR
; RUN: llc -mtriple=hppa-unknown-linux-gnu -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s --check-prefix=DWARF
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O0 -global-isel \
; RUN:   -stop-after=legalizer < %s | FileCheck %s --check-prefix=GISEL
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel \
; RUN:   -stop-after=parisc-prelegalizer-combiner < %s \
; RUN:   | FileCheck %s --check-prefix=GISEL
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -filetype=obj < %s \
; RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s --check-prefix=GISEL-DWARF

; A long long parameter arrives with its high word in %r25 and its low word in
; %r26.  A fragment's offset is its offset in memory, so on this big-endian
; target the high word is fragment 0 and the first DW_OP_piece, as gcc writes
; it (reg25 piece 4, reg26 piece 4).  Whether the parameter is described by
; the registers it arrived in (@once, used in the entry block only) or by its
; virtual registers (@twice, used in another block), %r25 is the first piece.
; Either way, as a parameter in one register is, it is described from the
; function's entry by the registers it arrives in, before they are copied.

; MIR-LABEL: name: once
; MIR:       DBG_VALUE $r25, $noreg, ![[X:[0-9]+]], !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; MIR-NEXT:  DBG_VALUE $r26, $noreg, ![[X]], !DIExpression(DW_OP_LLVM_fragment, 32, 32)
; MIR:       [[HI:%[0-9]+]]:gprc = COPY $r25
; MIR:       DBG_VALUE [[HI]], $noreg, !{{[0-9]+}}, !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; MIR-LABEL: name: twice
; MIR:       DBG_VALUE $r25, $noreg, ![[Y:[0-9]+]], !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; MIR-NEXT:  DBG_VALUE $r26, $noreg, ![[Y]], !DIExpression(DW_OP_LLVM_fragment, 32, 32)
; MIR:       [[LO:%[0-9]+]]:gprc = COPY $r26
; MIR:       [[HI:%[0-9]+]]:gprc = COPY $r25
; MIR-DAG:   [[LOV:%[0-9]+]]:gprc = COPY [[LO]]
; MIR-DAG:   [[HIV:%[0-9]+]]:gprc = COPY [[HI]]
; MIR-DAG:   DBG_VALUE [[HIV]], $noreg, ![[Y]], !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; MIR-DAG:   DBG_VALUE [[LOV]], $noreg, ![[Y]], !DIExpression(DW_OP_LLVM_fragment, 32, 32)

; @once copies %r25 to %r4 and %r26 to %r3 to keep them across the call.
; DWARF:       DW_AT_location
; DWARF-NEXT:    [0x{{0+}}, 0x{{[0-9a-f]+}}): DW_OP_reg25 R25, DW_OP_piece 0x4, DW_OP_reg26 R26, DW_OP_piece 0x4
; DWARF-NOT:     DW_AT_name
; DWARF:         DW_OP_reg4 R4, DW_OP_piece 0x4, DW_OP_reg3 R3, DW_OP_piece 0x4
; DWARF:       DW_AT_name ("x")
; DWARF:       DW_AT_low_pc (0x[[TWICE:[0-9a-f]+]])
; DWARF:       DW_AT_location
; DWARF-NEXT:    [0x[[TWICE]], 0x{{[0-9a-f]+}}): DW_OP_reg25 R25, DW_OP_piece 0x4, DW_OP_reg26 R26, DW_OP_piece 0x4
; DWARF:       DW_AT_name ("y")

; GlobalISel merges the two halves with a G_MERGE_VALUES and describes the
; merged value.  Whether the merge is erased by the legalizer's artifact
; combiner (-O0) or by the combiner as dead (-O2), its DBG_VALUE is split into
; fragments over the halves, high word first.  As in SelectionDAG, the
; parameter is also described from the entry by the registers it arrives in.
; GISEL-LABEL: name: once
; GISEL:       DBG_VALUE $r26, $noreg, ![[X:[0-9]+]], !DIExpression(DW_OP_LLVM_fragment, 32, 32)
; GISEL-NEXT:  DBG_VALUE $r25, $noreg, ![[X]], !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; GISEL-NEXT:  [[LO:%[0-9]+]]:_(s32) = COPY $r26
; GISEL:       [[HI:%[0-9]+]]:_(s32) = COPY $r25
; GISEL-NOT:   G_MERGE_VALUES
; GISEL-DAG:   DBG_VALUE [[HI]](s32), $noreg, ![[X]], !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; GISEL-DAG:   DBG_VALUE [[LO]](s32), $noreg, ![[X]], !DIExpression(DW_OP_LLVM_fragment, 32, 32)
; GISEL-LABEL: name: twice
; GISEL:       DBG_VALUE $r26, $noreg, ![[Y:[0-9]+]], !DIExpression(DW_OP_LLVM_fragment, 32, 32)
; GISEL-NEXT:  DBG_VALUE $r25, $noreg, ![[Y]], !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; GISEL-NEXT:  [[LO:%[0-9]+]]:_(s32) = COPY $r26
; GISEL:       [[HI:%[0-9]+]]:_(s32) = COPY $r25
; GISEL-NOT:   G_MERGE_VALUES
; GISEL-DAG:   DBG_VALUE [[HI]](s32), $noreg, ![[Y]], !DIExpression(DW_OP_LLVM_fragment, 0, 32)
; GISEL-DAG:   DBG_VALUE [[LO]](s32), $noreg, ![[Y]], !DIExpression(DW_OP_LLVM_fragment, 32, 32)

; GISEL-DWARF:       DW_AT_location
; GISEL-DWARF-NEXT:    [0x{{0+}}, 0x{{[0-9a-f]+}}): DW_OP_reg25 R25, DW_OP_piece 0x4, DW_OP_reg26 R26, DW_OP_piece 0x4
; GISEL-DWARF-NEXT:    DW_OP_reg25 R25, DW_OP_piece 0x4, DW_OP_reg3 R3, DW_OP_piece 0x4
; GISEL-DWARF-NEXT:    DW_OP_reg4 R4, DW_OP_piece 0x4, DW_OP_reg3 R3, DW_OP_piece 0x4
; GISEL-DWARF:       DW_AT_name ("x")
; GISEL-DWARF:       DW_AT_low_pc (0x[[TWICE:[0-9a-f]+]])
; GISEL-DWARF:       DW_AT_location
; GISEL-DWARF-NEXT:    [0x[[TWICE]], 0x{{[0-9a-f]+}}): DW_OP_reg25 R25, DW_OP_piece 0x4, DW_OP_reg26 R26, DW_OP_piece 0x4
; GISEL-DWARF-NEXT:    DW_OP_reg4 R4, DW_OP_piece 0x4, DW_OP_reg3 R3, DW_OP_piece 0x4
; GISEL-DWARF:       DW_AT_name ("y")

define void @once(i64 %x) !dbg !5 {
entry:
    #dbg_value(i64 %x, !10, !DIExpression(), !11)
  call void @h(), !dbg !11
  call void @use(i64 %x), !dbg !11
  ret void, !dbg !11
}

define void @twice(i64 %y, i1 %c) !dbg !12 {
entry:
    #dbg_value(i64 %y, !13, !DIExpression(), !14)
  call void @h(), !dbg !14
  br i1 %c, label %then, label %done, !dbg !14

then:
  call void @use(i64 %y), !dbg !14
  br label %done, !dbg !14

done:
  ret void, !dbg !14
}

declare void @h()
declare void @use(i64)

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "PA-RISC split parameter test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "p.c", directory: "/")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!5 = distinct !DISubprogram(name: "once", scope: !1, file: !1, line: 2, type: !6, scopeLine: 2, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !9)
!6 = !DISubroutineType(types: !7)
!7 = !{null, !8}
!8 = !DIBasicType(name: "long long", size: 64, encoding: DW_ATE_signed)
!9 = !{!10}
!10 = !DILocalVariable(name: "x", arg: 1, scope: !5, file: !1, line: 2, type: !8)
!11 = !DILocation(line: 2, scope: !5)
!12 = distinct !DISubprogram(name: "twice", scope: !1, file: !1, line: 3, type: !6, scopeLine: 3, flags: DIFlagPrototyped, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !15)
!13 = !DILocalVariable(name: "y", arg: 1, scope: !12, file: !1, line: 3, type: !8)
!14 = !DILocation(line: 3, scope: !12)
!15 = !{!13}
