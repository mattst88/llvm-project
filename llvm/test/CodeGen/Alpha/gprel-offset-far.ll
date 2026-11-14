; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev67 -relocation-model=pic < %s | FileCheck %s

; An offset too large for a displacement stays with the object's address when
; that address has another use.  Moving it out of the indexed address made the
; generic reassociation, which finds (add (gprel big), 40000) in the DAG, move
; it back, forever.
; CHECK-LABEL: far:
; CHECK:       ldah $[[H:[0-9]+]], big($29) !gprelhigh
; CHECK:       lda $[[L:[0-9]+]], big($[[H]]) !gprellow
; CHECK:       addq $[[L]], ${{[0-9]+}}, $[[F:[0-9]+]]
; CHECK:       s8addq $16, $[[F]], $[[A:[0-9]+]]
; CHECK-DAG:   ldt [[V:\$f[0-9]+]], 0($[[A]])
; CHECK-DAG:   ldt $f0, 0($[[F]])
; CHECK:       stt [[V]], big($[[H]]) !gprellow
; CHECK:       ret
@big = dso_local global [8000 x double] zeroinitializer

define void @far(i64 %i, ptr %q) nounwind {
  %a = getelementptr inbounds double, ptr getelementptr (i8, ptr @big, i64 40000), i64 %i
  %v = load double, ptr %a
  store double %v, ptr @big
  %w = load double, ptr getelementptr (i8, ptr @big, i64 40000)
  store double %w, ptr %q
  ret void
}
