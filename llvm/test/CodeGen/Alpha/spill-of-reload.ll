; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s | FileCheck %s

; A value reloaded from its spill slot and carried round a loop unchanged is
; still in that slot: the inline spiller, which knows a reload when
; isLoadFromStackSlot tells it, does not spill it again on the back edge.
; Reduced from bzip2's BZ2_decompress.

; CHECK-LABEL: f:
; CHECK:       ldq [[R:\$[0-9]+]], [[SLOT:[0-9]+]]($30) # 8-byte Folded Reload
; CHECK-NOT:   stq [[R]], [[SLOT]]($30)
; CHECK:       ret

define i1 @f(ptr %s, ptr %save_i, ptr %gBase.3, ptr %gLimit.3, i32 %groupNo.3, i32 %nSelectors.11, i32 %nGroups.12, i32 %alphaSize.13, i1 %cmp1867, i1 %cmp1873.not, ptr %gBase.2, i1 %cmp1897, i1 %cmp1883) {
entry:
  switch i32 0, label %sw.bb [
    i32 39, label %if.end.sw.bb2075_crit_edge
    i32 11, label %if.end.sw.bb62_crit_edge
    i32 12, label %if.end.sw.bb119_crit_edge
    i32 13, label %if.end.sw.bb176_crit_edge
    i32 38, label %sw.bb2009
    i32 37, label %if.end.sw.bb1878_crit_edge
    i32 36, label %sw.bb1812
    i32 19, label %if.end.sw.bb565_crit_edge
  ]

if.end.sw.bb1878_crit_edge:                       ; preds = %entry
  br label %sw.bb1878

if.end.sw.bb2075_crit_edge:                       ; preds = %entry
  br label %save_state_and_return

if.end.sw.bb565_crit_edge:                        ; preds = %entry
  ret i1 false

if.end.sw.bb176_crit_edge:                        ; preds = %entry
  br label %save_state_and_return

if.end.sw.bb119_crit_edge:                        ; preds = %entry
  br label %save_state_and_return

if.end.sw.bb62_crit_edge:                         ; preds = %entry
  br label %save_state_and_return

sw.bb:                                            ; preds = %entry
  ret i1 false

sw.bb1812:                                        ; preds = %entry
  br label %while.cond1865

while.cond1865:                                   ; preds = %if.end1900, %sw.bb1812
  %alphaSize.12 = phi i32 [ 0, %sw.bb1812 ], [ %nGroups.12, %if.end1900 ]
  br i1 %cmp1867, label %save_state_and_return, label %if.end1870

if.end1870:                                       ; preds = %while.cond1865
  br i1 %cmp1873.not, label %sw.bb1878, label %save_state_and_return

sw.bb1878:                                        ; preds = %if.end1870, %if.end.sw.bb1878_crit_edge
  %zj.11 = phi i32 [ 0, %if.end.sw.bb1878_crit_edge ], [ %groupNo.3, %if.end1870 ]
  %zvec.1 = phi i32 [ 0, %if.end.sw.bb1878_crit_edge ], [ %alphaSize.13, %if.end1870 ]
  store i32 0, ptr %gBase.2, align 8
  br label %if.end1894

if.end1894:                                       ; preds = %if.end1900, %sw.bb1878
  br i1 %cmp1897, label %save_state_and_return, label %if.end1900

if.end1900:                                       ; preds = %if.end1894
  br i1 %cmp1883, label %while.cond1865, label %if.end1894

sw.bb2009:                                        ; preds = %entry
  ret i1 false

save_state_and_return:                            ; preds = %if.end1894, %if.end1870, %while.cond1865, %if.end.sw.bb62_crit_edge, %if.end.sw.bb119_crit_edge, %if.end.sw.bb176_crit_edge, %if.end.sw.bb2075_crit_edge
  %gBase.14 = phi ptr [ null, %while.cond1865 ], [ null, %if.end.sw.bb176_crit_edge ], [ %s, %if.end1870 ], [ null, %if.end1894 ], [ null, %if.end.sw.bb2075_crit_edge ], [ null, %if.end.sw.bb62_crit_edge ], [ null, %if.end.sw.bb119_crit_edge ]
  %gSel.14 = phi i32 [ 0, %while.cond1865 ], [ 0, %if.end.sw.bb176_crit_edge ], [ 0, %if.end1870 ], [ %nSelectors.11, %if.end1894 ], [ 0, %if.end.sw.bb2075_crit_edge ], [ 0, %if.end.sw.bb62_crit_edge ], [ 0, %if.end.sw.bb119_crit_edge ]
  %zj.10 = phi i32 [ 0, %while.cond1865 ], [ 0, %if.end.sw.bb176_crit_edge ], [ 0, %if.end1870 ], [ 1, %if.end1894 ], [ 0, %if.end.sw.bb2075_crit_edge ], [ 0, %if.end.sw.bb62_crit_edge ], [ 0, %if.end.sw.bb119_crit_edge ]
  %zvec.10 = phi i32 [ 0, %while.cond1865 ], [ 0, %if.end.sw.bb176_crit_edge ], [ 0, %if.end1870 ], [ %zvec.1, %if.end1894 ], [ 0, %if.end.sw.bb2075_crit_edge ], [ 0, %if.end.sw.bb62_crit_edge ], [ 0, %if.end.sw.bb119_crit_edge ]
  %curr.18 = phi i32 [ 0, %while.cond1865 ], [ 0, %if.end.sw.bb176_crit_edge ], [ 0, %if.end1870 ], [ %zj.11, %if.end1894 ], [ 0, %if.end.sw.bb2075_crit_edge ], [ 0, %if.end.sw.bb62_crit_edge ], [ 0, %if.end.sw.bb119_crit_edge ]
  %alphaSize.22 = phi i32 [ 0, %while.cond1865 ], [ 0, %if.end.sw.bb176_crit_edge ], [ %alphaSize.12, %if.end1870 ], [ 0, %if.end1894 ], [ 0, %if.end.sw.bb2075_crit_edge ], [ 0, %if.end.sw.bb62_crit_edge ], [ 0, %if.end.sw.bb119_crit_edge ]
  store i32 %alphaSize.22, ptr %gLimit.3, align 8
  store i32 %curr.18, ptr %save_i, align 4
  store i32 %zvec.10, ptr %s, align 8
  store i32 %zj.10, ptr %save_i, align 4
  store i32 %gSel.14, ptr %gBase.3, align 8
  store ptr %gBase.14, ptr null, align 8
  ret i1 false
}
