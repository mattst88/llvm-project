; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,BWX
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev5 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NOBWX

; A store aligned to half its size is a store of each half, given an
; instruction that stores one.

; CHECK-LABEL: half:
; BWX:         srl $17, 8, $[[H:[0-9]+]]
; BWX-DAG:     stb $17, 0($16)
; BWX-DAG:     stb $[[H]], 1($16)
; NOBWX:       ldq_u
; NOBWX:       stq_u
; CHECK:       ret
define void @half(ptr %p, i16 %v) {
  store i16 %v, ptr %p, align 1
  ret void
}

; CHECK-LABEL: word:
; BWX:         srl $17, 16, $[[H:[0-9]+]]
; BWX-DAG:     stw $17, 0($16)
; BWX-DAG:     stw $[[H]], 2($16)
; NOBWX:       ldq_u
; NOBWX:       stq_u
; CHECK:       ret
define void @word(ptr %p, i32 %v) {
  store i32 %v, ptr %p, align 2
  ret void
}

; CHECK-LABEL: zero:
; BWX-DAG:     stb $31, 0($16)
; BWX-DAG:     stb $31, 1($16)
; NOBWX:       stq_u
; CHECK:       ret
define void @zero(ptr %p) {
  store i16 0, ptr %p, align 1
  ret void
}
