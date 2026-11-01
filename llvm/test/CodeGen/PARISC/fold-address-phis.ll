; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 \
; RUN:   -parisc-enable-strength-reduce-mul=false \
; RUN:   -stop-after=parisc-fold-address-phis < %s | FileCheck %s
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -O2 \
; RUN:   -parisc-enable-strength-reduce-mul=false \
; RUN:   -stop-after=parisc-fold-address-phis < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu -O2 \
; RUN:   -parisc-enable-fold-address-phis=false \
; RUN:   -stop-after=codegenprepare < %s | FileCheck %s --check-prefix=OFF

; A pointer phi of one address, base plus a constant, is recomputed in its
; block instead of carried in a register from each predecessor.

; CHECK-LABEL: define void @diamond(
; CHECK:       join:
; CHECK-NEXT:    %p.addr = getelementptr i8, ptr %s, {{i32|i64}} 64532
; CHECK-NEXT:    store i32 %v, ptr %p.addr
; OFF-LABEL:   define void @diamond(
; OFF:           phi ptr
define void @diamond(ptr %s, i1 %c, i32 %v) {
entry:
  br i1 %c, label %a, label %b
a:
  %p1 = getelementptr inbounds i8, ptr %s, i32 64532
  store i32 1, ptr %p1
  br label %join
b:
  %p2 = getelementptr inbounds i8, ptr %s, i32 64532
  store i32 2, ptr %p2
  br label %join
join:
  %p = phi ptr [ %p1, %a ], [ %p2, %b ]
  store i32 %v, ptr %p
  ret void
}

; Phis that feed each other round a loop all reach the same address; the
; header's phi is only resolved by looking through the latch's.
; CHECK-LABEL: define void @loop(
; CHECK-NOT:     phi ptr
; CHECK:       exit:
; CHECK-NEXT:    %q.addr = getelementptr i8, ptr %s, {{i32|i64}} 100000
define void @loop(ptr %s, i32 %n, i1 %c) {
entry:
  %p0 = getelementptr inbounds i8, ptr %s, i32 100000
  br label %head
head:
  %p = phi ptr [ %p0, %entry ], [ %r, %latch ]
  %i = phi i32 [ 0, %entry ], [ %i1, %latch ]
  br i1 %c, label %x, label %latch
x:
  %px = getelementptr i8, ptr %s, i32 100000
  br label %latch
latch:
  %r = phi ptr [ %px, %x ], [ %p, %head ]
  store i32 %i, ptr %r
  %i1 = add i32 %i, 1
  %d = icmp eq i32 %i1, %n
  br i1 %d, label %exit, label %head
exit:
  %q = phi ptr [ %r, %latch ]
  store i32 0, ptr %q
  ret void
}

; A phi of the base itself becomes the base.
; CHECK-LABEL: define void @zero(
; CHECK-NOT:     phi ptr
; CHECK:         store i32 %v, ptr %s
define void @zero(ptr %s, i1 %c, i32 %v) {
entry:
  br i1 %c, label %a, label %join
a:
  %p1 = getelementptr i8, ptr %s, i32 0
  br label %join
join:
  %p = phi ptr [ %p1, %a ], [ %s, %entry ]
  store i32 %v, ptr %p
  ret void
}

; Different offsets, or a base that is not an argument or global, keep the phi.
; CHECK-LABEL: define void @differ(
; CHECK:         phi ptr
define void @differ(ptr %s, i1 %c, i32 %v) {
entry:
  br i1 %c, label %a, label %b
a:
  %p1 = getelementptr i8, ptr %s, i32 64532
  br label %join
b:
  %p2 = getelementptr i8, ptr %s, i32 64536
  br label %join
join:
  %p = phi ptr [ %p1, %a ], [ %p2, %b ]
  store i32 %v, ptr %p
  ret void
}

; CHECK-LABEL: define void @loaded_base(
; CHECK:         phi ptr
define void @loaded_base(ptr %pp, i1 %c, i32 %v) {
entry:
  %s = load ptr, ptr %pp
  br i1 %c, label %a, label %b
a:
  %p1 = getelementptr i8, ptr %s, i32 64532
  br label %join
b:
  %p2 = getelementptr i8, ptr %s, i32 64532
  br label %join
join:
  %p = phi ptr [ %p1, %a ], [ %p2, %b ]
  store i32 %v, ptr %p
  ret void
}

@g = global [100000 x i8] zeroinitializer

; CHECK-LABEL: define void @global(
; CHECK-NOT:     phi ptr
; CHECK:         store i32 %v, ptr getelementptr (i8, ptr @g, {{i32|i64}} 70000)
define void @global(i1 %c, i32 %v) {
entry:
  br i1 %c, label %a, label %b
a:
  br label %join
b:
  br label %join
join:
  %p = phi ptr [ getelementptr (i8, ptr @g, i32 70000), %a ],
              [ getelementptr (i8, ptr @g, i32 70000), %b ]
  store i32 %v, ptr %p
  ret void
}
