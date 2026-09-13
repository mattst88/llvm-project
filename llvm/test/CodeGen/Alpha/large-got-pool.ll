; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic \
; RUN:   -mattr=+large-got < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic -O0 \
; RUN:   -global-isel -global-isel-abort=1 -mattr=+large-got < %s \
; RUN:   | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic \
; RUN:   -mattr=+large-got -filetype=obj < %s \
; RUN:   | llvm-readelf -r - | FileCheck %s --check-prefix=OBJ
; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic -O0 < %s \
; RUN:   | FileCheck %s --check-prefix=NOPOOL
; RUN: sed 's/musttail call/call/' %s | llc -mtriple=alpha-unknown-linux-gnu \
; RUN:   -relocation-model=pic -mattr=+large-got,+small-data \
; RUN:   | FileCheck %s --check-prefix=NOPOOL

; One object's GOT holds at most 8192 entries, and a generated source file that
; refers to more undefined symbols than that (libc's ctest) cannot link.  There
; is no relocation for a GOT load split across ldah and ldq, so an explicit
; -mlarge-got gives each such symbol a private pointer in .data.rel.ro, which
; an R_ALPHA_REFQUAD resolves as the GOT entry would have been, and loads it
; gp-relative.  The -O0 default only covers local calls, and -msmall-data
; promises a small GOT (a musttail to another gp is refused there, so that run
; makes it an ordinary call).

; NOPOOL-NOT: alpha.got
; NOPOOL:     ldq {{.*}}!literal
; NOPOOL-NOT: alpha.got

@ext = external global [4 x i64]
@hid = external hidden global i64
@loc = dso_local global i64 0
@tls = external thread_local global i64
declare i64 @fn(i64)

; CHECK-LABEL: data:
; CHECK:      ldah $[[#R:]], .L.alpha.got.ext($29) !gprelhigh
; CHECK-NOT:  alpha.got
; CHECK:      ldq $[[#P:]], .L.alpha.got.ext($[[#R]]) !gprellow
; CHECK:      ldq $[[#]], {{0|16}}($[[#P]])
; CHECK:      ldq $[[#]], {{0|16}}($[[#P]])
; CHECK-NOT:  alpha.got
; CHECK:      hid($[[#]]) !gprellow
; CHECK-NOT:  alpha.got
; CHECK:      loc($[[#]]) !gprellow
; CHECK-NOT:  alpha.got
; CHECK:      jsr $26, ($27) !lituse_tlsgd
; CHECK-NOT:  alpha.got
; CHECK:      ret
define i64 @data() {
  %a = load i64, ptr @ext
  %p = getelementptr i64, ptr @ext, i64 2
  %b = load i64, ptr %p
  %h = load i64, ptr @hid
  %l = load i64, ptr @loc
  %t = load i64, ptr @tls
  %s1 = add i64 %a, %b
  %s2 = add i64 %s1, %h
  %s3 = add i64 %s2, %l
  %s4 = add i64 %s3, %t
  ret i64 %s4
}

; CHECK-LABEL: addr:
; CHECK:      ldah $[[#R:]], .L.alpha.got.fn($29) !gprelhigh
; CHECK-NEXT: ldq $0, .L.alpha.got.fn($[[#R]]) !gprellow
; CHECK-NEXT: ret
define ptr @addr() {
  ret ptr @fn
}

; A call goes through the pointer like any indirect call.
; CHECK-LABEL: call:
; CHECK:      ldah $[[#R:]], .L.alpha.got.fn($29) !gprelhigh
; CHECK-NEXT: ldq $27, .L.alpha.got.fn($[[#R]]) !gprellow
; CHECK-NEXT: jsr $26, ($27)
; CHECK-NEXT: ldgp $29, 0($26)
define i64 @call(i64 %x) {
  %r = call i64 @fn(i64 %x)
  %s = add i64 %r, 1
  ret i64 %s
}

; CHECK-LABEL: must:
; CHECK:      ldah $[[#R:]], .L.alpha.got.fn($29) !gprelhigh
; CHECK-NEXT: ldq $27, .L.alpha.got.fn($[[#R]]) !gprellow
; CHECK:      jmp $31, ($27), 0
define i64 @must(i64 %x) {
  %r = musttail call i64 @fn(i64 %x)
  ret i64 %r
}

; One pointer per symbol, shared by every function.
; CHECK:      .section .data.rel.ro,"aw",@progbits
; CHECK-DAG:  .L.alpha.got.ext:
; CHECK-DAG:  .8byte ext
; CHECK-DAG:  .L.alpha.got.fn:
; CHECK-DAG:  .8byte fn
; CHECK-NOT:  {{^\.L\.alpha\.got\.}}

; OBJ:     Relocation section '.rela.data.rel.ro'
; OBJ-DAG: R_ALPHA_REFQUAD {{.*}} ext + 0
; OBJ-DAG: R_ALPHA_REFQUAD {{.*}} fn + 0
; OBJ-NOT: R_ALPHA_LITERAL {{.*}} {{ext|fn|hid|loc}} +
