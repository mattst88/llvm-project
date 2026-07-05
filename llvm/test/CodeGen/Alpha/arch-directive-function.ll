; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s \
; RUN:   | llvm-mc -triple=alpha-unknown-linux-gnu -filetype=null

; A function that has features the module lacks needs a .arch of its own, or an
; assembler rejects its instructions.  .arch replaces the previous one, so the
; next function goes back.

; CHECK: .arch ev4
; CHECK-LABEL: base:
; CHECK-NOT: .arch
; CHECK-LABEL: count:
; CHECK:     .arch ev6
; CHECK:     ctpop
; CHECK-LABEL: store:
; CHECK:     .arch ev56
; CHECK:     stb
; CHECK-LABEL: store2:
; CHECK-NOT: .arch
; CHECK:     stb
; CHECK-LABEL: last:
; CHECK:     .arch ev4
define i64 @base(i64 %x) {
  ret i64 %x
}

define i64 @count(i64 %x) "target-features"="+cix,+bwx" {
  %r = call i64 @llvm.ctpop.i64(i64 %x)
  ret i64 %r
}

define void @store(ptr %p, i8 %x) "target-features"="+bwx" {
  store i8 %x, ptr %p
  ret void
}

define void @store2(ptr %p, i8 %x) "target-features"="+bwx" {
  store i8 %x, ptr %p
  ret void
}

define i64 @last(i64 %x) {
  ret i64 %x
}
