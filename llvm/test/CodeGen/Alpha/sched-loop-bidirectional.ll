; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 \
; RUN:   -O2 < %s | FileCheck %s

; The four quarter-rounds of a salsa20 column round are independent chains.
; Scheduled bottom-up only, a single-block loop ran each to its end through the
; same two temporaries before starting the next, and the 21264's 20-entry
; integer issue queue could not overlap them.  Scheduled from both ends, the
; four rotations by 7 start before the first rotation by 9.

; CHECK-LABEL: cols:
; CHECK:       Inner Loop Header
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK-NOT:   sll {{\$[0-9]+}}, 9,
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK-NOT:   sll {{\$[0-9]+}}, 9,
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK-NOT:   sll {{\$[0-9]+}}, 9,
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK:       bne

define void @cols(ptr %x, i64 %n) {
entry:
  %p0 = getelementptr i32, ptr %x, i64 0
  %in0 = load i32, ptr %p0
  %p1 = getelementptr i32, ptr %x, i64 1
  %in1 = load i32, ptr %p1
  %p2 = getelementptr i32, ptr %x, i64 2
  %in2 = load i32, ptr %p2
  %p3 = getelementptr i32, ptr %x, i64 3
  %in3 = load i32, ptr %p3
  %p4 = getelementptr i32, ptr %x, i64 4
  %in4 = load i32, ptr %p4
  %p5 = getelementptr i32, ptr %x, i64 5
  %in5 = load i32, ptr %p5
  %p6 = getelementptr i32, ptr %x, i64 6
  %in6 = load i32, ptr %p6
  %p7 = getelementptr i32, ptr %x, i64 7
  %in7 = load i32, ptr %p7
  %p8 = getelementptr i32, ptr %x, i64 8
  %in8 = load i32, ptr %p8
  %p9 = getelementptr i32, ptr %x, i64 9
  %in9 = load i32, ptr %p9
  %p10 = getelementptr i32, ptr %x, i64 10
  %in10 = load i32, ptr %p10
  %p11 = getelementptr i32, ptr %x, i64 11
  %in11 = load i32, ptr %p11
  %p12 = getelementptr i32, ptr %x, i64 12
  %in12 = load i32, ptr %p12
  %p13 = getelementptr i32, ptr %x, i64 13
  %in13 = load i32, ptr %p13
  %p14 = getelementptr i32, ptr %x, i64 14
  %in14 = load i32, ptr %p14
  %p15 = getelementptr i32, ptr %x, i64 15
  %in15 = load i32, ptr %p15
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %loop ]
  %x0 = phi i32 [ %in0, %entry ], [ %v4, %loop ]
  %x1 = phi i32 [ %in1, %entry ], [ %v7, %loop ]
  %x2 = phi i32 [ %in2, %entry ], [ %v10, %loop ]
  %x3 = phi i32 [ %in3, %entry ], [ %v13, %loop ]
  %x4 = phi i32 [ %in4, %entry ], [ %v1, %loop ]
  %x5 = phi i32 [ %in5, %entry ], [ %v8, %loop ]
  %x6 = phi i32 [ %in6, %entry ], [ %v11, %loop ]
  %x7 = phi i32 [ %in7, %entry ], [ %v14, %loop ]
  %x8 = phi i32 [ %in8, %entry ], [ %v2, %loop ]
  %x9 = phi i32 [ %in9, %entry ], [ %v5, %loop ]
  %x10 = phi i32 [ %in10, %entry ], [ %v12, %loop ]
  %x11 = phi i32 [ %in11, %entry ], [ %v15, %loop ]
  %x12 = phi i32 [ %in12, %entry ], [ %v3, %loop ]
  %x13 = phi i32 [ %in13, %entry ], [ %v6, %loop ]
  %x14 = phi i32 [ %in14, %entry ], [ %v9, %loop ]
  %x15 = phi i32 [ %in15, %entry ], [ %v16, %loop ]
  %s1 = add i32 %x0, %x12
  %r1 = call i32 @llvm.fshl.i32(i32 %s1, i32 %s1, i32 7)
  %v1 = xor i32 %x4, %r1
  %s2 = add i32 %v1, %x0
  %r2 = call i32 @llvm.fshl.i32(i32 %s2, i32 %s2, i32 9)
  %v2 = xor i32 %x8, %r2
  %s3 = add i32 %v2, %v1
  %r3 = call i32 @llvm.fshl.i32(i32 %s3, i32 %s3, i32 13)
  %v3 = xor i32 %x12, %r3
  %s4 = add i32 %v3, %v2
  %r4 = call i32 @llvm.fshl.i32(i32 %s4, i32 %s4, i32 18)
  %v4 = xor i32 %x0, %r4
  %s5 = add i32 %x5, %x1
  %r5 = call i32 @llvm.fshl.i32(i32 %s5, i32 %s5, i32 7)
  %v5 = xor i32 %x9, %r5
  %s6 = add i32 %v5, %x5
  %r6 = call i32 @llvm.fshl.i32(i32 %s6, i32 %s6, i32 9)
  %v6 = xor i32 %x13, %r6
  %s7 = add i32 %v6, %v5
  %r7 = call i32 @llvm.fshl.i32(i32 %s7, i32 %s7, i32 13)
  %v7 = xor i32 %x1, %r7
  %s8 = add i32 %v7, %v6
  %r8 = call i32 @llvm.fshl.i32(i32 %s8, i32 %s8, i32 18)
  %v8 = xor i32 %x5, %r8
  %s9 = add i32 %x10, %x6
  %r9 = call i32 @llvm.fshl.i32(i32 %s9, i32 %s9, i32 7)
  %v9 = xor i32 %x14, %r9
  %s10 = add i32 %v9, %x10
  %r10 = call i32 @llvm.fshl.i32(i32 %s10, i32 %s10, i32 9)
  %v10 = xor i32 %x2, %r10
  %s11 = add i32 %v10, %v9
  %r11 = call i32 @llvm.fshl.i32(i32 %s11, i32 %s11, i32 13)
  %v11 = xor i32 %x6, %r11
  %s12 = add i32 %v11, %v10
  %r12 = call i32 @llvm.fshl.i32(i32 %s12, i32 %s12, i32 18)
  %v12 = xor i32 %x10, %r12
  %s13 = add i32 %x15, %x11
  %r13 = call i32 @llvm.fshl.i32(i32 %s13, i32 %s13, i32 7)
  %v13 = xor i32 %x3, %r13
  %s14 = add i32 %v13, %x15
  %r14 = call i32 @llvm.fshl.i32(i32 %s14, i32 %s14, i32 9)
  %v14 = xor i32 %x7, %r14
  %s15 = add i32 %v14, %v13
  %r15 = call i32 @llvm.fshl.i32(i32 %s15, i32 %s15, i32 13)
  %v15 = xor i32 %x11, %r15
  %s16 = add i32 %v15, %v14
  %r16 = call i32 @llvm.fshl.i32(i32 %s16, i32 %s16, i32 18)
  %v16 = xor i32 %x15, %r16
  %i.next = add i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %loop

exit:
  store i32 %v4, ptr %p0
  store i32 %v7, ptr %p1
  store i32 %v10, ptr %p2
  store i32 %v13, ptr %p3
  store i32 %v1, ptr %p4
  store i32 %v8, ptr %p5
  store i32 %v11, ptr %p6
  store i32 %v14, ptr %p7
  store i32 %v2, ptr %p8
  store i32 %v5, ptr %p9
  store i32 %v12, ptr %p10
  store i32 %v15, ptr %p11
  store i32 %v3, ptr %p12
  store i32 %v6, ptr %p13
  store i32 %v9, ptr %p14
  store i32 %v16, ptr %p15
  ret void
}

; Unrolling leaves a loop of two blocks when the trip count is not a multiple
; of the unroll count, as in flops' polynomial loops; it is scheduled the same
; way.

; CHECK-LABEL: cols2:
; CHECK:       Loop Header
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK-NOT:   sll {{\$[0-9]+}}, 9,
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK-NOT:   sll {{\$[0-9]+}}, 9,
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK-NOT:   sll {{\$[0-9]+}}, 9,
; CHECK:       sll {{\$[0-9]+}}, 7,
; CHECK:       bne

define void @cols2(ptr %x, i64 %n, ptr %cnt) {
entry:
  %p0 = getelementptr i32, ptr %x, i64 0
  %in0 = load i32, ptr %p0
  %p1 = getelementptr i32, ptr %x, i64 1
  %in1 = load i32, ptr %p1
  %p2 = getelementptr i32, ptr %x, i64 2
  %in2 = load i32, ptr %p2
  %p3 = getelementptr i32, ptr %x, i64 3
  %in3 = load i32, ptr %p3
  %p4 = getelementptr i32, ptr %x, i64 4
  %in4 = load i32, ptr %p4
  %p5 = getelementptr i32, ptr %x, i64 5
  %in5 = load i32, ptr %p5
  %p6 = getelementptr i32, ptr %x, i64 6
  %in6 = load i32, ptr %p6
  %p7 = getelementptr i32, ptr %x, i64 7
  %in7 = load i32, ptr %p7
  %p8 = getelementptr i32, ptr %x, i64 8
  %in8 = load i32, ptr %p8
  %p9 = getelementptr i32, ptr %x, i64 9
  %in9 = load i32, ptr %p9
  %p10 = getelementptr i32, ptr %x, i64 10
  %in10 = load i32, ptr %p10
  %p11 = getelementptr i32, ptr %x, i64 11
  %in11 = load i32, ptr %p11
  %p12 = getelementptr i32, ptr %x, i64 12
  %in12 = load i32, ptr %p12
  %p13 = getelementptr i32, ptr %x, i64 13
  %in13 = load i32, ptr %p13
  %p14 = getelementptr i32, ptr %x, i64 14
  %in14 = load i32, ptr %p14
  %p15 = getelementptr i32, ptr %x, i64 15
  %in15 = load i32, ptr %p15
  br label %loop

loop:
  %i = phi i64 [ 0, %entry ], [ %i.next, %latch ]
  %x0 = phi i32 [ %in0, %entry ], [ %v4, %latch ]
  %x1 = phi i32 [ %in1, %entry ], [ %v7, %latch ]
  %x2 = phi i32 [ %in2, %entry ], [ %v10, %latch ]
  %x3 = phi i32 [ %in3, %entry ], [ %v13, %latch ]
  %x4 = phi i32 [ %in4, %entry ], [ %v1, %latch ]
  %x5 = phi i32 [ %in5, %entry ], [ %v8, %latch ]
  %x6 = phi i32 [ %in6, %entry ], [ %v11, %latch ]
  %x7 = phi i32 [ %in7, %entry ], [ %v14, %latch ]
  %x8 = phi i32 [ %in8, %entry ], [ %v2, %latch ]
  %x9 = phi i32 [ %in9, %entry ], [ %v5, %latch ]
  %x10 = phi i32 [ %in10, %entry ], [ %v12, %latch ]
  %x11 = phi i32 [ %in11, %entry ], [ %v15, %latch ]
  %x12 = phi i32 [ %in12, %entry ], [ %v3, %latch ]
  %x13 = phi i32 [ %in13, %entry ], [ %v6, %latch ]
  %x14 = phi i32 [ %in14, %entry ], [ %v9, %latch ]
  %x15 = phi i32 [ %in15, %entry ], [ %v16, %latch ]
  %s1 = add i32 %x0, %x12
  %r1 = call i32 @llvm.fshl.i32(i32 %s1, i32 %s1, i32 7)
  %v1 = xor i32 %x4, %r1
  %s2 = add i32 %v1, %x0
  %r2 = call i32 @llvm.fshl.i32(i32 %s2, i32 %s2, i32 9)
  %v2 = xor i32 %x8, %r2
  %s3 = add i32 %v2, %v1
  %r3 = call i32 @llvm.fshl.i32(i32 %s3, i32 %s3, i32 13)
  %v3 = xor i32 %x12, %r3
  %s4 = add i32 %v3, %v2
  %r4 = call i32 @llvm.fshl.i32(i32 %s4, i32 %s4, i32 18)
  %v4 = xor i32 %x0, %r4
  %s5 = add i32 %x5, %x1
  %r5 = call i32 @llvm.fshl.i32(i32 %s5, i32 %s5, i32 7)
  %v5 = xor i32 %x9, %r5
  %s6 = add i32 %v5, %x5
  %r6 = call i32 @llvm.fshl.i32(i32 %s6, i32 %s6, i32 9)
  %v6 = xor i32 %x13, %r6
  %s7 = add i32 %v6, %v5
  %r7 = call i32 @llvm.fshl.i32(i32 %s7, i32 %s7, i32 13)
  %v7 = xor i32 %x1, %r7
  %s8 = add i32 %v7, %v6
  %r8 = call i32 @llvm.fshl.i32(i32 %s8, i32 %s8, i32 18)
  %v8 = xor i32 %x5, %r8
  %s9 = add i32 %x10, %x6
  %r9 = call i32 @llvm.fshl.i32(i32 %s9, i32 %s9, i32 7)
  %v9 = xor i32 %x14, %r9
  %s10 = add i32 %v9, %x10
  %r10 = call i32 @llvm.fshl.i32(i32 %s10, i32 %s10, i32 9)
  %v10 = xor i32 %x2, %r10
  %s11 = add i32 %v10, %v9
  %r11 = call i32 @llvm.fshl.i32(i32 %s11, i32 %s11, i32 13)
  %v11 = xor i32 %x6, %r11
  %s12 = add i32 %v11, %v10
  %r12 = call i32 @llvm.fshl.i32(i32 %s12, i32 %s12, i32 18)
  %v12 = xor i32 %x10, %r12
  %s13 = add i32 %x15, %x11
  %r13 = call i32 @llvm.fshl.i32(i32 %s13, i32 %s13, i32 7)
  %v13 = xor i32 %x3, %r13
  %s14 = add i32 %v13, %x15
  %r14 = call i32 @llvm.fshl.i32(i32 %s14, i32 %s14, i32 9)
  %v14 = xor i32 %x7, %r14
  %s15 = add i32 %v14, %v13
  %r15 = call i32 @llvm.fshl.i32(i32 %s15, i32 %s15, i32 13)
  %v15 = xor i32 %x11, %r15
  %s16 = add i32 %v15, %v14
  %r16 = call i32 @llvm.fshl.i32(i32 %s16, i32 %s16, i32 18)
  %v16 = xor i32 %x15, %r16
  %i.next = add i64 %i, 1
  %done = icmp eq i64 %i.next, %n
  br i1 %done, label %exit, label %latch

latch:
  store volatile i64 %i, ptr %cnt
  br label %loop

exit:
  store i32 %v4, ptr %p0
  store i32 %v7, ptr %p1
  store i32 %v10, ptr %p2
  store i32 %v13, ptr %p3
  store i32 %v1, ptr %p4
  store i32 %v8, ptr %p5
  store i32 %v11, ptr %p6
  store i32 %v14, ptr %p7
  store i32 %v2, ptr %p8
  store i32 %v5, ptr %p9
  store i32 %v12, ptr %p10
  store i32 %v15, ptr %p11
  store i32 %v3, ptr %p12
  store i32 %v6, ptr %p13
  store i32 %v9, ptr %p14
  store i32 %v16, ptr %p15
  ret void
}
