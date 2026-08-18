; RUN: not llc -mtriple=alpha-unknown-linux-gnu -O0 -global-isel \
; RUN:   -global-isel-abort=2 -mattr=+reserve-r8 < %s 2>&1 | FileCheck %s

; Only an integer register can be reserved, so a register variable is a
; quadword.  Any other width is left to SelectionDAG, which rejects it.
; CHECK: warning: Instruction selection used fallback path for narrow
; CHECK: error: {{.*}}cannot use llvm.read_register with illegal type
define i32 @narrow() {
  %v = call i32 @llvm.read_register.i32(metadata !0)
  ret i32 %v
}

declare i32 @llvm.read_register.i32(metadata)

!0 = !{!"$8"}
