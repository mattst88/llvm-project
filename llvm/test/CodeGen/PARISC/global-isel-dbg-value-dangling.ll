; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs -stop-after=reg-bank-select < %s \
; RUN:   | FileCheck %s --check-prefix=RBS
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs -stop-after=reg-bank-select < %s \
; RUN:   | FileCheck %s --check-prefix=RBS
; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs -filetype=obj < %s -o /dev/null
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs -filetype=obj < %s -o /dev/null

; The legalizer narrows an i128 or an i40 into words and erases the wide
; instruction, but a debug value naming it keeps the vreg, with no def and a
; width no register has.  RegBankSelect still maps the debug value, and a
; word-sized mapping of it asserted, so -g alone broke compiles that -g0 did
; not.  (A merge's debug value is split over its sources when it is erased, so
; the i128 one here describes x + 1, which no fragment can express.)

; RBS-LABEL: name: wide
; RBS: DBG_VALUE %{{[0-9]+}}:_(s128), $noreg, !{{[0-9]+}}, !DIExpression(DW_OP_plus_uconst, 1, DW_OP_stack_value),
; RBS-LABEL: name: odd
; RBS: DBG_VALUE %{{[0-9]+}}:gpr(s40), $noreg, !{{[0-9]+}}, !DIExpression(DW_OP_LLVM_fragment, 0, 40)

define void @wide(ptr %p, i64 %a, i64 %b) !dbg !5 {
  %za = zext i64 %a to i128
  %s = shl nuw i128 %za, 64
  %zb = zext i64 %b to i128
  %v = or disjoint i128 %s, %zb
    #dbg_value(i128 %s, !9, !DIExpression(DW_OP_plus_uconst, 1, DW_OP_stack_value), !11)
  store i128 %v, ptr %p, align 8, !dbg !11
  ret void, !dbg !11
}

define void @odd(ptr %p, i32 %a) !dbg !12 {
  %e = sext i32 %a to i40
    #dbg_value(i40 %e, !13, !DIExpression(DW_OP_LLVM_fragment, 0, 40), !14)
  %z = zext i40 %e to i64
  store i64 %z, ptr %p, align 8, !dbg !14
  ret void, !dbg !14
}

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}

!0 = distinct !DICompileUnit(language: DW_LANG_C99, file: !1, producer: "clang", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "t.c", directory: "/")
!2 = !{i32 2, !"Debug Info Version", i32 3}
!3 = !{i32 7, !"Dwarf Version", i32 5}
!4 = !DISubroutineType(types: !{null})
!5 = distinct !DISubprogram(name: "wide", scope: !1, file: !1, line: 1, type: !4, scopeLine: 1, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !{!9})
!8 = !DIBasicType(name: "__int128", size: 128, encoding: DW_ATE_signed)
!9 = !DILocalVariable(name: "x", scope: !5, file: !1, line: 1, type: !8)
!11 = !DILocation(line: 1, scope: !5)
!12 = distinct !DISubprogram(name: "odd", scope: !1, file: !1, line: 2, type: !4, scopeLine: 2, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !{!13})
!13 = !DILocalVariable(name: "y", scope: !12, file: !1, line: 2, type: !15)
!14 = !DILocation(line: 2, scope: !12)
!15 = !DIBasicType(name: "long long", size: 64, encoding: DW_ATE_signed)
