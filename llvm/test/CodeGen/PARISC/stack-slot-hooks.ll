; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -pass-remarks-missed=regalloc \
; RUN:   -o /dev/null %s 2>&1 | FileCheck %s

; isLoadFromStackSlot and isStoreToStackSlot have to recognise every spill the
; target emits, or the spiller and StackSlotColoring keep redundant ones.
; Greedy counts spills through the same hooks and reports them.

; CHECK: 1 spills {{.*}}1 reloads {{.*}}generated in function
define i32 @gpr(i32 %x) {
  call void asm sideeffect "", "~{r3},~{r4},~{r5},~{r6},~{r7},~{r8},~{r9},~{r10},~{r11},~{r12},~{r13},~{r14},~{r15},~{r16},~{r17},~{r18},~{r19},~{r20},~{r21},~{r22},~{r23},~{r24},~{r25},~{r26},~{r28},~{r29},~{r31},~{r1},~{r2}"()
  ret i32 %x
}

; CHECK: 1 spills {{.*}}1 reloads {{.*}}generated in function
define double @fpr64(double %x) {
  call void asm sideeffect "", "~{fr4},~{fr5},~{fr6},~{fr7},~{fr8},~{fr9},~{fr10},~{fr11},~{fr12},~{fr13},~{fr14},~{fr15},~{fr16},~{fr17},~{fr18},~{fr19},~{fr20},~{fr21},~{fr22},~{fr23},~{fr24},~{fr25},~{fr26},~{fr27},~{fr28},~{fr29},~{fr30},~{fr31}"()
  ret double %x
}

; CHECK: 1 spills {{.*}}1 reloads {{.*}}generated in function
define float @fpr32(float %x) {
  call void asm sideeffect "", "~{fr4},~{fr5},~{fr6},~{fr7},~{fr8},~{fr9},~{fr10},~{fr11},~{fr12},~{fr13},~{fr14},~{fr15},~{fr16},~{fr17},~{fr18},~{fr19},~{fr20},~{fr21},~{fr22},~{fr23},~{fr24},~{fr25},~{fr26},~{fr27},~{fr28},~{fr29},~{fr30},~{fr31}"()
  ret float %x
}
