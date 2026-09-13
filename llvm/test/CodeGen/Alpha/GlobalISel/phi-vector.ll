; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s

; A phi of a vector had no rule, so a function merging one fell back even
; though everything around the phi is split into elements.  It is split the
; same way.

define void @ints(i1 %c, ptr %a, ptr %b, ptr %o) {
; CHECK-LABEL: ints:
; CHECK:      ldl $0, 0($17)
; CHECK:      ldl $3, 12($17)
; CHECK:      ldl $0, 0($18)
; CHECK:      ldl $3, 12($18)
; CHECK:      stl $0, 0($19)
; CHECK:      stl $3, 12($19)
  br i1 %c, label %t, label %e
t:
  %x = load <4 x i32>, ptr %a
  br label %j
e:
  %y = load <4 x i32>, ptr %b
  br label %j
j:
  %v = phi <4 x i32> [ %x, %t ], [ %y, %e ]
  store <4 x i32> %v, ptr %o
  ret void
}

define void @doubles(i1 %c, ptr %a, ptr %b, ptr %o) {
; CHECK-LABEL: doubles:
; CHECK:      ldq $0, 0($17)
; CHECK:      ldq $1, 8($17)
; CHECK:      ldq $0, 0($18)
; CHECK:      ldq $1, 8($18)
; CHECK:      stq $0, 0($19)
; CHECK:      stq $1, 8($19)
  br i1 %c, label %t, label %e
t:
  %x = load <2 x double>, ptr %a
  br label %j
e:
  %y = load <2 x double>, ptr %b
  br label %j
j:
  %v = phi <2 x double> [ %x, %t ], [ %y, %e ]
  store <2 x double> %v, ptr %o
  ret void
}

define <2 x i64> @quads(i1 %c, <2 x i64> %a, <2 x i64> %b) {
; CHECK-LABEL: quads:
; CHECK:      addq $18, $20, $20
; CHECK:      addq $19, $21, $21
; CHECK:      ret
  br i1 %c, label %t, label %j
t:
  %s = add <2 x i64> %a, %b
  br label %j
j:
  %v = phi <2 x i64> [ %s, %t ], [ %b, %0 ]
  ret <2 x i64> %v
}
