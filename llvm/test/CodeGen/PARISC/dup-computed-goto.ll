; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -tail-dup-placement=false \
; RUN:   < %s | FileCheck %s --check-prefix=ON
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -tail-dup-placement=false \
; RUN:   -parisc-dup-dispatch-max-size=0 < %s | FileCheck %s --check-prefix=OFF

; A handler's two paths, through the release call and around it, join at its
; dispatch.  The path through the call gets its own copy of the dispatch, so
; each path has an indirect branch for the PA-8900 to predict.
; Block placement's tail duplication would copy it too, so the last two runs
; turn that off to see this pass alone.

; CHECK-LABEL: interp:
; CHECK:       comb,= [[R:%r[0-9]+]], %r0, [[FREE:.LBB0_[0-9]+]]
; CHECK:       ; %join
; CHECK:       ldb,mb 2(%r26), [[R]]
; CHECK-NEXT:  ldwx,s [[R]](%r3), [[R]]
; CHECK-NEXT:  ldo 1(%r28), %r28
; CHECK-NEXT:  bv,n %r0([[R]])
; CHECK-NEXT:  [[FREE]]:
; CHECK:       bl release, %r2
; CHECK:       ldb,mb 2(%r26), [[R]]
; CHECK-NEXT:  ldwx,s [[R]](%r3), [[R]]
; CHECK-NEXT:  ldo 1(%r28), %r28
; CHECK-NEXT:  bv,n %r0([[R]])

; ON-LABEL:    interp:
; ON-COUNT-4:  bv,n
; ON-NOT:      bv,n
; ON-LABEL:    .Lfunc_end0:

; OFF-LABEL: interp:
; OFF-COUNT-3: bv,n
; OFF-NOT:     bv,n
; OFF-LABEL: .Lfunc_end0:

@targets = internal constant [3 x ptr] [ptr blockaddress(@interp, %h0), ptr blockaddress(@interp, %h1), ptr blockaddress(@interp, %done)]

declare void @release(ptr)

define i32 @interp(ptr %code, ptr %obj) {
entry:
  %op0 = load i8, ptr %code
  %i0 = zext i8 %op0 to i32
  %s0 = getelementptr [3 x ptr], ptr @targets, i32 0, i32 %i0
  %t0 = load ptr, ptr %s0
  indirectbr ptr %t0, [label %h0, label %h1, label %done]

h0:
  %pc0 = phi ptr [ %code, %entry ], [ %pc.n, %join ], [ %pc1, %h1 ]
  %acc0 = phi i32 [ 0, %entry ], [ %acc.n, %join ], [ %acc1, %h1 ]
  %rc = load i32, ptr %obj
  %rc.d = add i32 %rc, -1
  store i32 %rc.d, ptr %obj
  %z = icmp eq i32 %rc.d, 0
  br i1 %z, label %free, label %join, !prof !0

free:
  call void @release(ptr %obj)
  br label %join

join:
  %acc.n = add i32 %acc0, 1
  %pc.n = getelementptr i8, ptr %pc0, i32 2
  %op = load i8, ptr %pc.n
  %i = zext i8 %op to i32
  %s = getelementptr [3 x ptr], ptr @targets, i32 0, i32 %i
  %t = load ptr, ptr %s
  indirectbr ptr %t, [label %h0, label %h1, label %done]

h1:
  %pc1 = phi ptr [ %code, %entry ], [ %pc.n, %join ], [ %pc1, %h1 ]
  %acc1 = phi i32 [ 0, %entry ], [ %acc.n, %join ], [ %acc1, %h1 ]
  %op1 = load i8, ptr %pc1
  %j = zext i8 %op1 to i32
  %s1 = getelementptr [3 x ptr], ptr @targets, i32 0, i32 %j
  %t1 = load ptr, ptr %s1
  indirectbr ptr %t1, [label %h0, label %h1, label %done]

done:
  %r = phi i32 [ 0, %entry ], [ %acc.n, %join ], [ %acc1, %h1 ]
  ret i32 %r
}

!0 = !{!"branch_weights", i32 1, i32 99}
