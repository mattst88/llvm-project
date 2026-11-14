; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; Two DES rounds a loop iteration: each loads a key pair, xors it into one
; half and looks the eight six-bit pieces up in the S-box tables.  The loop's
; acyclic critical path is barely longer than its cyclic one, but the body is
; long enough that GenericScheduler judged it limited by the reorder buffer.
; In that mode it weighs latency only for the first instruction of a cycle
; and picks the rest in source order, so the prefetch's address arithmetic and
; the second key's rotate went ahead of the first key's lookups, and the eight
; table loads of each round trailed their indices by a dozen instructions.
; Alpha keeps the normal latency heuristic: the loop starts on both keys and
; their indices, and the prefetch waits until the lookups are under way.

; CHECK-LABEL: rounds:
; CHECK:       {{^}}.LBB0_2: # %do.body
; CHECK-NEXT:  # =>This Inner Loop Header
; CHECK-NEXT:  ldl [[K0:\$[0-9]+]], 0($18)
; CHECK-NEXT:  ldl [[K1:\$[0-9]+]], 4($18)
; CHECK-NEXT:  addq
; CHECK-NEXT:  xor [[K0]], $17, [[U:\$[0-9]+]]
; CHECK-NEXT:  xor [[K1]], $17, [[T:\$[0-9]+]]
; CHECK-NEXT:  and [[U]], 252,
; CHECK-NEXT:  srl [[U]], 8,
; CHECK-NEXT:  srl [[U]], 16,
; CHECK-NEXT:  srl [[U]], 24,
; CHECK-NOT:   ldl $31
; CHECK:       ldl {{\$[0-9]+}}, 1536(
; CHECK:       ldl $31, 0(
; CHECK:       bne

@SP = external constant [8 x [64 x i32]], align 4

define signext i32 @rounds(i32 noundef signext %l, i32 noundef signext %r, ptr nofree noundef readonly captures(none) %ks, i32 noundef signext %n) {
entry:
  %cmp131 = icmp sgt i32 %n, 0
  br i1 %cmp131, label %do.body.preheader, label %for.cond.cleanup

do.body.preheader:                                ; preds = %entry
  %0 = zext nneg i32 %n to i64
  br label %do.body

for.cond.cleanup:                                 ; preds = %do.body, %entry
  %r.addr.0.lcssa = phi i32 [ %r, %entry ], [ %xor96, %do.body ]
  %l.addr.0.lcssa = phi i32 [ %l, %entry ], [ %xor42, %do.body ]
  %xor100 = xor i32 %l.addr.0.lcssa, %r.addr.0.lcssa
  ret i32 %xor100

do.body:                                          ; preds = %do.body.preheader, %do.body
  %indvars.iv = phi i64 [ 0, %do.body.preheader ], [ %indvars.iv.next, %do.body ]
  %l.addr.0134 = phi i32 [ %l, %do.body.preheader ], [ %xor42, %do.body ]
  %r.addr.0133 = phi i32 [ %r, %do.body.preheader ], [ %xor96, %do.body ]
  %arrayidx = getelementptr inbounds nuw [4 x i8], ptr %ks, i64 %indvars.iv
  %1 = load i32, ptr %arrayidx, align 4
  %xor = xor i32 %1, %r.addr.0133
  %arrayidx2 = getelementptr inbounds nuw i8, ptr %arrayidx, i64 4
  %2 = load i32, ptr %arrayidx2, align 4
  %xor3 = xor i32 %2, %r.addr.0133
  %or = tail call i32 @llvm.fshl.i32(i32 %xor3, i32 %xor3, i32 28)
  %shr4 = lshr i32 %xor, 2
  %and = and i32 %shr4, 63
  %idxprom5 = zext nneg i32 %and to i64
  %arrayidx6 = getelementptr inbounds nuw [4 x i8], ptr @SP, i64 %idxprom5
  %3 = load i32, ptr %arrayidx6, align 4
  %shr7 = lshr i32 %xor, 10
  %and8 = and i32 %shr7, 63
  %idxprom9 = zext nneg i32 %and8 to i64
  %arrayidx10 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 512), i64 %idxprom9
  %4 = load i32, ptr %arrayidx10, align 4
  %shr12 = lshr i32 %xor, 18
  %and13 = and i32 %shr12, 63
  %idxprom14 = zext nneg i32 %and13 to i64
  %arrayidx15 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1024), i64 %idxprom14
  %5 = load i32, ptr %arrayidx15, align 4
  %shr17 = lshr i32 %xor, 26
  %idxprom19 = zext nneg i32 %shr17 to i64
  %arrayidx20 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1536), i64 %idxprom19
  %6 = load i32, ptr %arrayidx20, align 4
  %shr22 = lshr i32 %or, 2
  %and23 = and i32 %shr22, 63
  %idxprom24 = zext nneg i32 %and23 to i64
  %arrayidx25 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 256), i64 %idxprom24
  %7 = load i32, ptr %arrayidx25, align 4
  %shr27 = lshr i32 %or, 10
  %and28 = and i32 %shr27, 63
  %idxprom29 = zext nneg i32 %and28 to i64
  %arrayidx30 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 768), i64 %idxprom29
  %8 = load i32, ptr %arrayidx30, align 4
  %shr32 = lshr i32 %or, 18
  %and33 = and i32 %shr32, 63
  %idxprom34 = zext nneg i32 %and33 to i64
  %arrayidx35 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1280), i64 %idxprom34
  %9 = load i32, ptr %arrayidx35, align 4
  %shr37 = lshr i32 %or, 26
  %idxprom39 = zext nneg i32 %shr37 to i64
  %arrayidx40 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1792), i64 %idxprom39
  %10 = load i32, ptr %arrayidx40, align 4
  %xor11 = xor i32 %3, %l.addr.0134
  %xor16 = xor i32 %xor11, %4
  %xor21 = xor i32 %xor16, %5
  %xor26 = xor i32 %xor21, %6
  %xor31 = xor i32 %xor26, %7
  %xor36 = xor i32 %xor31, %8
  %xor41 = xor i32 %xor36, %9
  %xor42 = xor i32 %xor41, %10
  %arrayidx47 = getelementptr inbounds nuw i8, ptr %arrayidx, i64 8
  %11 = load i32, ptr %arrayidx47, align 4
  %xor48 = xor i32 %xor42, %11
  %arrayidx52 = getelementptr inbounds nuw i8, ptr %arrayidx, i64 12
  %12 = load i32, ptr %arrayidx52, align 4
  %xor53 = xor i32 %xor42, %12
  %or56 = tail call i32 @llvm.fshl.i32(i32 %xor53, i32 %xor53, i32 28)
  %shr57 = lshr i32 %xor48, 2
  %and58 = and i32 %shr57, 63
  %idxprom59 = zext nneg i32 %and58 to i64
  %arrayidx60 = getelementptr inbounds nuw [4 x i8], ptr @SP, i64 %idxprom59
  %13 = load i32, ptr %arrayidx60, align 4
  %shr61 = lshr i32 %xor48, 10
  %and62 = and i32 %shr61, 63
  %idxprom63 = zext nneg i32 %and62 to i64
  %arrayidx64 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 512), i64 %idxprom63
  %14 = load i32, ptr %arrayidx64, align 4
  %shr66 = lshr i32 %xor48, 18
  %and67 = and i32 %shr66, 63
  %idxprom68 = zext nneg i32 %and67 to i64
  %arrayidx69 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1024), i64 %idxprom68
  %15 = load i32, ptr %arrayidx69, align 4
  %shr71 = lshr i32 %xor48, 26
  %idxprom73 = zext nneg i32 %shr71 to i64
  %arrayidx74 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1536), i64 %idxprom73
  %16 = load i32, ptr %arrayidx74, align 4
  %shr76 = lshr i32 %or56, 2
  %and77 = and i32 %shr76, 63
  %idxprom78 = zext nneg i32 %and77 to i64
  %arrayidx79 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 256), i64 %idxprom78
  %17 = load i32, ptr %arrayidx79, align 4
  %shr81 = lshr i32 %or56, 10
  %and82 = and i32 %shr81, 63
  %idxprom83 = zext nneg i32 %and82 to i64
  %arrayidx84 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 768), i64 %idxprom83
  %18 = load i32, ptr %arrayidx84, align 4
  %shr86 = lshr i32 %or56, 18
  %and87 = and i32 %shr86, 63
  %idxprom88 = zext nneg i32 %and87 to i64
  %arrayidx89 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1280), i64 %idxprom88
  %19 = load i32, ptr %arrayidx89, align 4
  %shr91 = lshr i32 %or56, 26
  %idxprom93 = zext nneg i32 %shr91 to i64
  %arrayidx94 = getelementptr inbounds nuw [4 x i8], ptr getelementptr inbounds nuw (i8, ptr @SP, i64 1792), i64 %idxprom93
  %20 = load i32, ptr %arrayidx94, align 4
  %21 = xor i32 %13, %14
  %22 = xor i32 %21, %15
  %23 = xor i32 %22, %16
  %24 = xor i32 %23, %17
  %25 = xor i32 %24, %18
  %26 = xor i32 %25, %19
  %27 = xor i32 %26, %20
  %xor96 = xor i32 %27, %r.addr.0133
  %indvars.iv.next = add nuw nsw i64 %indvars.iv, 4
  %cmp = icmp samesign ult i64 %indvars.iv.next, %0
  br i1 %cmp, label %do.body, label %for.cond.cleanup
}

declare i32 @llvm.fshl.i32(i32, i32, i32)
