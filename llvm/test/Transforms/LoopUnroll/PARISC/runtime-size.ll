; RUN: opt -passes=loop-unroll -S -mtriple=hppa2.0-unknown-linux-gnu < %s | FileCheck %s

; A small innermost loop with an unknown trip count is unrolled at runtime.
; CHECK-LABEL: @small(
; CHECK: small.body.epil
define void @small(ptr %p, i32 %n) {
entry:
  br label %small.body

small.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %small.body ]
  %a = getelementptr inbounds i32, ptr %p, i32 %i
  store i32 %i, ptr %a
  %i.next = add i32 %i, 1
  %c = icmp ne i32 %i.next, %n
  br i1 %c, label %small.body, label %exit

exit:
  ret void
}

; One that could not be unrolled four times is not: its guard and remainder
; cost more than the branch it would save.
; CHECK-LABEL: @big(
; CHECK-NOT: unroll
; CHECK-NOT: .epil
; CHECK: ret void
define void @big(ptr %p, i32 %n) {
entry:
  br label %big.body

big.body:
  %i = phi i32 [ 0, %entry ], [ %i.next, %big.body ]
  %v = phi i32 [ 1, %entry ], [ %v59, %big.body ]
  %v0 = mul i32 %v, %i
  %v1 = mul i32 %v0, %i
  %v2 = mul i32 %v1, %i
  %v3 = mul i32 %v2, %i
  %v4 = mul i32 %v3, %i
  %v5 = mul i32 %v4, %i
  %v6 = mul i32 %v5, %i
  %v7 = mul i32 %v6, %i
  %v8 = mul i32 %v7, %i
  %v9 = mul i32 %v8, %i
  %v10 = mul i32 %v9, %i
  %v11 = mul i32 %v10, %i
  %v12 = mul i32 %v11, %i
  %v13 = mul i32 %v12, %i
  %v14 = mul i32 %v13, %i
  %v15 = mul i32 %v14, %i
  %v16 = mul i32 %v15, %i
  %v17 = mul i32 %v16, %i
  %v18 = mul i32 %v17, %i
  %v19 = mul i32 %v18, %i
  %v20 = mul i32 %v19, %i
  %v21 = mul i32 %v20, %i
  %v22 = mul i32 %v21, %i
  %v23 = mul i32 %v22, %i
  %v24 = mul i32 %v23, %i
  %v25 = mul i32 %v24, %i
  %v26 = mul i32 %v25, %i
  %v27 = mul i32 %v26, %i
  %v28 = mul i32 %v27, %i
  %v29 = mul i32 %v28, %i
  %v30 = mul i32 %v29, %i
  %v31 = mul i32 %v30, %i
  %v32 = mul i32 %v31, %i
  %v33 = mul i32 %v32, %i
  %v34 = mul i32 %v33, %i
  %v35 = mul i32 %v34, %i
  %v36 = mul i32 %v35, %i
  %v37 = mul i32 %v36, %i
  %v38 = mul i32 %v37, %i
  %v39 = mul i32 %v38, %i
  %v40 = mul i32 %v39, %i
  %v41 = mul i32 %v40, %i
  %v42 = mul i32 %v41, %i
  %v43 = mul i32 %v42, %i
  %v44 = mul i32 %v43, %i
  %v45 = mul i32 %v44, %i
  %v46 = mul i32 %v45, %i
  %v47 = mul i32 %v46, %i
  %v48 = mul i32 %v47, %i
  %v49 = mul i32 %v48, %i
  %v50 = mul i32 %v49, %i
  %v51 = mul i32 %v50, %i
  %v52 = mul i32 %v51, %i
  %v53 = mul i32 %v52, %i
  %v54 = mul i32 %v53, %i
  %v55 = mul i32 %v54, %i
  %v56 = mul i32 %v55, %i
  %v57 = mul i32 %v56, %i
  %v58 = mul i32 %v57, %i
  %v59 = mul i32 %v58, %i
  %a = getelementptr inbounds i32, ptr %p, i32 %i
  store i32 %v59, ptr %a
  %i.next = add i32 %i, 1
  %c = icmp ne i32 %i.next, %n
  br i1 %c, label %big.body, label %exit

exit:
  ret void
}
