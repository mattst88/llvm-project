; RUN: llc -mtriple=hppa-unknown-linux-gnu -emit-call-site-info \
; RUN:   -filetype=obj < %s | llvm-dwarfdump --debug-info - \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -emit-call-site-info \
; RUN:   -filetype=obj < %s | llvm-dwarfdump --debug-info - \
; RUN:   | FileCheck %s --check-prefixes=CHECK,WIDE

; What each argument register holds at a call, and a parameter's value as the
; entry value once the register it arrived in is reused, as gcc describes
; them.  A constant built from %r0 is a constant: a debugger reads DWARF
; register 0 as the processor status word.  The delay slot runs before the
; callee does, so what it sets is what the callee sees: narrow, the copy of 0
; into %r26 goes in the tail call's slot; wide, the one into %r26 goes in the
; slot of the b,l.  Wide, a word is widened by an extrd before it is passed,
; and the value says how.

; CHECK-LABEL: DW_AT_name ("consts")
; CHECK:       DW_TAG_call_site
; CHECK-NEXT:    DW_AT_call_origin {{.*}} "callee")
; CHECK:       DW_TAG_call_site_parameter
; CHECK-NEXT:    DW_AT_location (DW_OP_reg26 R26)
; CHECK-NEXT:    DW_AT_call_value (DW_OP_lit0)
; CHECK:       DW_TAG_call_site_parameter
; CHECK-NEXT:    DW_AT_location (DW_OP_reg24 R24)
; CHECK-NEXT:    DW_AT_call_value (DW_OP_constu 0x12345800)
; CHECK:       DW_TAG_call_site_parameter
; CHECK-NEXT:    DW_AT_location (DW_OP_reg25 R25)
; CHECK-NEXT:    DW_AT_call_value (DW_OP_lit5)
; CHECK:       DW_TAG_call_site_parameter
; CHECK-NEXT:    DW_AT_location (DW_OP_reg23 R23)
; NARROW-NEXT:   DW_AT_call_value (DW_OP_entry_value(DW_OP_reg26 R26))
; WIDE-NEXT:     DW_AT_call_value (DW_OP_entry_value(DW_OP_reg26 R26), DW_OP_convert ({{.*}}) "DW_ATE_signed_32", DW_OP_convert ({{.*}}) "DW_ATE_signed_64")

; The pair a long travels in narrow: the high word of the zero-extended one is
; 0, and each low word is the argument as it arrived.
; CHECK-LABEL: DW_AT_name ("widen")
; CHECK:       DW_TAG_call_site
; CHECK-NEXT:    DW_AT_call_origin {{.*}} "wide")
; NARROW:      DW_TAG_call_site_parameter
; NARROW-NEXT:   DW_AT_location (DW_OP_reg23 R23)
; NARROW-NEXT:   DW_AT_call_value (DW_OP_lit0)
; NARROW:      DW_TAG_call_site_parameter
; NARROW-NEXT:   DW_AT_location (DW_OP_reg26 R26)
; NARROW-NEXT:   DW_AT_call_value (DW_OP_entry_value(DW_OP_reg26 R26))
; NARROW:      DW_TAG_call_site_parameter
; NARROW-NEXT:   DW_AT_location (DW_OP_reg24 R24)
; NARROW-NEXT:   DW_AT_call_value (DW_OP_entry_value(DW_OP_reg25 R25))
; WIDE:        DW_TAG_call_site_parameter
; WIDE-NEXT:     DW_AT_location (DW_OP_reg25 R25)
; WIDE-NEXT:     DW_AT_call_value (DW_OP_entry_value(DW_OP_reg25 R25), DW_OP_convert ({{.*}}) "DW_ATE_unsigned_32", DW_OP_convert ({{.*}}) "DW_ATE_unsigned_64")
; WIDE:        DW_TAG_call_site_parameter
; WIDE-NEXT:     DW_AT_location (DW_OP_reg26 R26)
; WIDE-NEXT:     DW_AT_call_value (DW_OP_entry_value(DW_OP_reg26 R26), DW_OP_convert ({{.*}}) "DW_ATE_signed_32", DW_OP_convert ({{.*}}) "DW_ATE_signed_64")

; b is kept in %r4 across the calls, and after the last one each parameter is
; its entry value.
; CHECK-LABEL: DW_AT_name ("entry")
; CHECK:       DW_TAG_formal_parameter
; CHECK-NEXT:    DW_AT_location
; CHECK-NEXT:      DW_OP_reg26 R26
; CHECK-NEXT:      DW_OP_reg3 R3
; CHECK-NEXT:      DW_OP_entry_value(DW_OP_reg26 R26), DW_OP_stack_value)
; CHECK-NEXT:    DW_AT_name ("a")
; CHECK:       DW_TAG_formal_parameter
; CHECK-NEXT:    DW_AT_location
; CHECK-NEXT:      DW_OP_reg25 R25
; CHECK-NEXT:      DW_OP_reg4 R4
; CHECK-NEXT:      DW_OP_entry_value(DW_OP_reg25 R25), DW_OP_stack_value)
; CHECK-NEXT:    DW_AT_name ("b")
; CHECK:       DW_TAG_call_site
; CHECK-NEXT:    DW_AT_call_origin {{.*}} "take")
; CHECK:       DW_TAG_call_site_parameter
; CHECK-NEXT:    DW_AT_location (DW_OP_reg26 R26)
; NARROW-NEXT:   DW_AT_call_value (DW_OP_breg4 R4+0)
; WIDE-NEXT:     DW_AT_call_value (DW_OP_breg4 R4+0, DW_OP_convert ({{.*}}) "DW_ATE_signed_32", DW_OP_convert ({{.*}}) "DW_ATE_signed_64")
; CHECK:       DW_TAG_call_site
; CHECK-NEXT:    DW_AT_call_origin {{.*}} "take")
; CHECK:       DW_TAG_call_site_parameter
; CHECK-NEXT:    DW_AT_location (DW_OP_reg26 R26)
; NARROW-NEXT:   DW_AT_call_value (DW_OP_breg4 R4+1)
; WIDE-NEXT:     DW_AT_call_value (DW_OP_breg4 R4+1, DW_OP_convert ({{.*}}) "DW_ATE_signed_32", DW_OP_convert ({{.*}}) "DW_ATE_signed_64")

; Narrow, nothing can go in the slot of the call to h, which gets a nop.  The
; calls after it are described all the same; the 7 is hoisted into %r3.
; CHECK-LABEL: DW_AT_name ("loop")
; CHECK:       DW_TAG_call_site
; CHECK-NEXT:    DW_AT_call_origin {{.*}} "h")
; CHECK:       DW_TAG_call_site
; CHECK-NEXT:    DW_AT_call_origin {{.*}} "take")
; CHECK:       DW_TAG_call_site_parameter
; CHECK-NEXT:    DW_AT_location (DW_OP_reg26 R26)
; CHECK-NEXT:    DW_AT_call_value (DW_OP_breg3 R3+0)

define void @consts(i32 %a) !dbg !5 {
entry:
    #dbg_value(i32 %a, !10, !DIExpression(), !11)
  tail call void @callee(i32 0, i32 5, i32 305420288, i32 %a), !dbg !12
  ret void, !dbg !12
}

declare !dbg !13 void @callee(i32, i32, i32, i32)

define void @widen(i32 %x, i32 %y) !dbg !16 {
entry:
    #dbg_value(i32 %x, !21, !DIExpression(), !23)
    #dbg_value(i32 %y, !22, !DIExpression(), !23)
  %conv = sext i32 %x to i64, !dbg !24
  %conv1 = zext i32 %y to i64, !dbg !24
  tail call void @wide(i64 %conv, i64 %conv1), !dbg !24
  ret void, !dbg !24
}

declare !dbg !25 void @wide(i64, i64)

define i32 @entry(i32 %a, i32 %b) !dbg !30 {
entry:
    #dbg_value(i32 %a, !34, !DIExpression(), !36)
    #dbg_value(i32 %b, !35, !DIExpression(), !36)
  %call = tail call i32 @take(i32 %b), !dbg !37
  %add = add nsw i32 %b, 1, !dbg !37
  %call1 = tail call i32 @take(i32 %add), !dbg !37
  %add2 = add nsw i32 %call1, %a, !dbg !37
  ret i32 %add2, !dbg !37
}

declare !dbg !38 i32 @take(i32)

define void @loop(i32 %a) !dbg !41 {
entry:
  br label %body

body:
  call void @h(), !dbg !42
  %r = call i32 @take(i32 %a), !dbg !42
  %c = icmp ne i32 %r, 0
  br i1 %c, label %body, label %done

done:
  ret void, !dbg !42
}

declare !dbg !43 void @h()

!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!2, !3}

!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, isOptimized: true, emissionKind: FullDebug)
!1 = !DIFile(filename: "t.c", directory: "/")
!2 = !{i32 7, !"Dwarf Version", i32 5}
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = !DIBasicType(name: "int", size: 32, encoding: DW_ATE_signed)
!5 = distinct !DISubprogram(name: "consts", scope: !1, file: !1, line: 4, type: !6, scopeLine: 4, flags: DIFlagPrototyped | DIFlagAllCallsDescribed, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !8)
!6 = !DISubroutineType(types: !7)
!7 = !{null, !4}
!8 = !{!10}
!10 = !DILocalVariable(name: "a", arg: 1, scope: !5, file: !1, line: 4, type: !4)
!11 = !DILocation(line: 0, scope: !5)
!12 = !DILocation(line: 4, scope: !5)
!13 = !DISubprogram(name: "callee", scope: !1, file: !1, line: 1, type: !14, flags: DIFlagPrototyped, spFlags: DISPFlagOptimized)
!14 = !DISubroutineType(types: !15)
!15 = !{null, !4, !4, !4, !4}
!16 = distinct !DISubprogram(name: "widen", scope: !1, file: !1, line: 5, type: !17, scopeLine: 5, flags: DIFlagPrototyped | DIFlagAllCallsDescribed, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !20)
!17 = !DISubroutineType(types: !18)
!18 = !{null, !4, !19}
!19 = !DIBasicType(name: "unsigned int", size: 32, encoding: DW_ATE_unsigned)
!20 = !{!21, !22}
!21 = !DILocalVariable(name: "x", arg: 1, scope: !16, file: !1, line: 5, type: !4)
!22 = !DILocalVariable(name: "y", arg: 2, scope: !16, file: !1, line: 5, type: !19)
!23 = !DILocation(line: 0, scope: !16)
!24 = !DILocation(line: 5, scope: !16)
!25 = !DISubprogram(name: "wide", scope: !1, file: !1, line: 2, type: !26, flags: DIFlagPrototyped, spFlags: DISPFlagOptimized)
!26 = !DISubroutineType(types: !27)
!27 = !{null, !28, !29}
!28 = !DIBasicType(name: "long", size: 64, encoding: DW_ATE_signed)
!29 = !DIBasicType(name: "unsigned long", size: 64, encoding: DW_ATE_unsigned)
!30 = distinct !DISubprogram(name: "entry", scope: !1, file: !1, line: 6, type: !31, scopeLine: 6, flags: DIFlagPrototyped | DIFlagAllCallsDescribed, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0, retainedNodes: !33)
!31 = !DISubroutineType(types: !32)
!32 = !{!4, !4, !4}
!33 = !{!34, !35}
!34 = !DILocalVariable(name: "a", arg: 1, scope: !30, file: !1, line: 6, type: !4)
!35 = !DILocalVariable(name: "b", arg: 2, scope: !30, file: !1, line: 6, type: !4)
!36 = !DILocation(line: 0, scope: !30)
!37 = !DILocation(line: 6, scope: !30)
!38 = !DISubprogram(name: "take", scope: !1, file: !1, line: 3, type: !39, flags: DIFlagPrototyped, spFlags: DISPFlagOptimized)
!39 = !DISubroutineType(types: !40)
!40 = !{!4, !4}
!41 = distinct !DISubprogram(name: "loop", scope: !1, file: !1, line: 7, type: !44, scopeLine: 7, flags: DIFlagPrototyped | DIFlagAllCallsDescribed, spFlags: DISPFlagDefinition | DISPFlagOptimized, unit: !0)
!42 = !DILocation(line: 7, scope: !41)
!43 = !DISubprogram(name: "h", scope: !1, file: !1, line: 2, type: !44, flags: DIFlagPrototyped, spFlags: DISPFlagOptimized)
!44 = !DISubroutineType(types: !45)
!45 = !{null}
