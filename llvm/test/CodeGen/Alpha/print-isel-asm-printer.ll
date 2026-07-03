; RUN: llc -mtriple=alpha-unknown-linux-gnu -print-after=alpha-isel < %s \
; RUN:   -o /dev/null 2>&1 | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -print-before=alpha-asm-printer < %s \
; RUN:   -o /dev/null 2>&1 | FileCheck %s --check-prefix=ASM

; Instruction selection and the asm printer can be named on the command line.

; CHECK: IR Dump After Alpha DAG->DAG Pattern Instruction Selection (alpha-isel)
; ASM:   IR Dump Before Alpha Assembly Printer (alpha-asm-printer)
define i64 @f(i64 %x) {
  ret i64 %x
}
