; RUN: opt -mtriple=hppa2.0-unknown-linux-gnu -passes=inline -S < %s | FileCheck %s
;
; A body too big for the default threshold is inlined only when nothing in it
; still calls: the call that remains would keep the caller's frame.

declare void @f()
declare void @die() noreturn

define i32 @leaf(i32 %x) {
  %a1 = add i32 %x, %x
  %a2 = add i32 %a1, %x
  %a3 = add i32 %a2, %x
  %a4 = add i32 %a3, %x
  %a5 = add i32 %a4, %x
  %a6 = add i32 %a5, %x
  %a7 = add i32 %a6, %x
  %a8 = add i32 %a7, %x
  %a9 = add i32 %a8, %x
  %a10 = add i32 %a9, %x
  %a11 = add i32 %a10, %x
  %a12 = add i32 %a11, %x
  %a13 = add i32 %a12, %x
  %a14 = add i32 %a13, %x
  %a15 = add i32 %a14, %x
  %a16 = add i32 %a15, %x
  %a17 = add i32 %a16, %x
  %a18 = add i32 %a17, %x
  %a19 = add i32 %a18, %x
  %a20 = add i32 %a19, %x
  %a21 = add i32 %a20, %x
  %a22 = add i32 %a21, %x
  %a23 = add i32 %a22, %x
  %a24 = add i32 %a23, %x
  %a25 = add i32 %a24, %x
  %a26 = add i32 %a25, %x
  %a27 = add i32 %a26, %x
  %a28 = add i32 %a27, %x
  %a29 = add i32 %a28, %x
  %a30 = add i32 %a29, %x
  %a31 = add i32 %a30, %x
  %a32 = add i32 %a31, %x
  %a33 = add i32 %a32, %x
  %a34 = add i32 %a33, %x
  %a35 = add i32 %a34, %x
  %a36 = add i32 %a35, %x
  %a37 = add i32 %a36, %x
  %a38 = add i32 %a37, %x
  %a39 = add i32 %a38, %x
  %a40 = add i32 %a39, %x
  %a41 = add i32 %a40, %x
  %a42 = add i32 %a41, %x
  %a43 = add i32 %a42, %x
  %a44 = add i32 %a43, %x
  %a45 = add i32 %a44, %x
  %a46 = add i32 %a45, %x
  %a47 = add i32 %a46, %x
  %a48 = add i32 %a47, %x
  %a49 = add i32 %a48, %x
  %a50 = add i32 %a49, %x
  %a51 = add i32 %a50, %x
  %a52 = add i32 %a51, %x
  %a53 = add i32 %a52, %x
  %a54 = add i32 %a53, %x
  %a55 = add i32 %a54, %x
  %a56 = add i32 %a55, %x
  %a57 = add i32 %a56, %x
  %a58 = add i32 %a57, %x
  %a59 = add i32 %a58, %x
  %a60 = add i32 %a59, %x
  %a61 = add i32 %a60, %x
  %a62 = add i32 %a61, %x
  %a63 = add i32 %a62, %x
  %a64 = add i32 %a63, %x
  %a65 = add i32 %a64, %x
  %a66 = add i32 %a65, %x
  %a67 = add i32 %a66, %x
  %a68 = add i32 %a67, %x
  %a69 = add i32 %a68, %x
  %a70 = add i32 %a69, %x
  %a71 = add i32 %a70, %x
  %a72 = add i32 %a71, %x
  %a73 = add i32 %a72, %x
  %a74 = add i32 %a73, %x
  %a75 = add i32 %a74, %x
  %a76 = add i32 %a75, %x
  %a77 = add i32 %a76, %x
  %a78 = add i32 %a77, %x
  %a79 = add i32 %a78, %x
  %a80 = add i32 %a79, %x
  %a81 = add i32 %a80, %x
  %a82 = add i32 %a81, %x
  %a83 = add i32 %a82, %x
  %a84 = add i32 %a83, %x
  %a85 = add i32 %a84, %x
  %a86 = add i32 %a85, %x
  %a87 = add i32 %a86, %x
  %a88 = add i32 %a87, %x
  %a89 = add i32 %a88, %x
  %a90 = add i32 %a89, %x
  %a91 = add i32 %a90, %x
  %a92 = add i32 %a91, %x
  %a93 = add i32 %a92, %x
  %a94 = add i32 %a93, %x
  %a95 = add i32 %a94, %x
  %a96 = add i32 %a95, %x
  %a97 = add i32 %a96, %x
  %a98 = add i32 %a97, %x
  %a99 = add i32 %a98, %x
  %a100 = add i32 %a99, %x
  ret i32 %a100
}

define i32 @leaf_noreturn(i32 %x, i1 %c) {
  br i1 %c, label %bad, label %ok
bad:
  call void @die()
  unreachable
ok:
  %a1 = add i32 %x, %x
  %a2 = add i32 %a1, %x
  %a3 = add i32 %a2, %x
  %a4 = add i32 %a3, %x
  %a5 = add i32 %a4, %x
  %a6 = add i32 %a5, %x
  %a7 = add i32 %a6, %x
  %a8 = add i32 %a7, %x
  %a9 = add i32 %a8, %x
  %a10 = add i32 %a9, %x
  %a11 = add i32 %a10, %x
  %a12 = add i32 %a11, %x
  %a13 = add i32 %a12, %x
  %a14 = add i32 %a13, %x
  %a15 = add i32 %a14, %x
  %a16 = add i32 %a15, %x
  %a17 = add i32 %a16, %x
  %a18 = add i32 %a17, %x
  %a19 = add i32 %a18, %x
  %a20 = add i32 %a19, %x
  %a21 = add i32 %a20, %x
  %a22 = add i32 %a21, %x
  %a23 = add i32 %a22, %x
  %a24 = add i32 %a23, %x
  %a25 = add i32 %a24, %x
  %a26 = add i32 %a25, %x
  %a27 = add i32 %a26, %x
  %a28 = add i32 %a27, %x
  %a29 = add i32 %a28, %x
  %a30 = add i32 %a29, %x
  %a31 = add i32 %a30, %x
  %a32 = add i32 %a31, %x
  %a33 = add i32 %a32, %x
  %a34 = add i32 %a33, %x
  %a35 = add i32 %a34, %x
  %a36 = add i32 %a35, %x
  %a37 = add i32 %a36, %x
  %a38 = add i32 %a37, %x
  %a39 = add i32 %a38, %x
  %a40 = add i32 %a39, %x
  %a41 = add i32 %a40, %x
  %a42 = add i32 %a41, %x
  %a43 = add i32 %a42, %x
  %a44 = add i32 %a43, %x
  %a45 = add i32 %a44, %x
  %a46 = add i32 %a45, %x
  %a47 = add i32 %a46, %x
  %a48 = add i32 %a47, %x
  %a49 = add i32 %a48, %x
  %a50 = add i32 %a49, %x
  %a51 = add i32 %a50, %x
  %a52 = add i32 %a51, %x
  %a53 = add i32 %a52, %x
  %a54 = add i32 %a53, %x
  %a55 = add i32 %a54, %x
  %a56 = add i32 %a55, %x
  %a57 = add i32 %a56, %x
  %a58 = add i32 %a57, %x
  %a59 = add i32 %a58, %x
  %a60 = add i32 %a59, %x
  %a61 = add i32 %a60, %x
  %a62 = add i32 %a61, %x
  %a63 = add i32 %a62, %x
  %a64 = add i32 %a63, %x
  %a65 = add i32 %a64, %x
  %a66 = add i32 %a65, %x
  %a67 = add i32 %a66, %x
  %a68 = add i32 %a67, %x
  %a69 = add i32 %a68, %x
  %a70 = add i32 %a69, %x
  %a71 = add i32 %a70, %x
  %a72 = add i32 %a71, %x
  %a73 = add i32 %a72, %x
  %a74 = add i32 %a73, %x
  %a75 = add i32 %a74, %x
  %a76 = add i32 %a75, %x
  %a77 = add i32 %a76, %x
  %a78 = add i32 %a77, %x
  %a79 = add i32 %a78, %x
  %a80 = add i32 %a79, %x
  %a81 = add i32 %a80, %x
  %a82 = add i32 %a81, %x
  %a83 = add i32 %a82, %x
  %a84 = add i32 %a83, %x
  %a85 = add i32 %a84, %x
  %a86 = add i32 %a85, %x
  %a87 = add i32 %a86, %x
  %a88 = add i32 %a87, %x
  %a89 = add i32 %a88, %x
  %a90 = add i32 %a89, %x
  %a91 = add i32 %a90, %x
  %a92 = add i32 %a91, %x
  %a93 = add i32 %a92, %x
  %a94 = add i32 %a93, %x
  %a95 = add i32 %a94, %x
  %a96 = add i32 %a95, %x
  %a97 = add i32 %a96, %x
  %a98 = add i32 %a97, %x
  %a99 = add i32 %a98, %x
  %a100 = add i32 %a99, %x
  ret i32 %a100
}

define i32 @nonleaf(i32 %x) {
  call void @f()
  %a1 = add i32 %x, %x
  %a2 = add i32 %a1, %x
  %a3 = add i32 %a2, %x
  %a4 = add i32 %a3, %x
  %a5 = add i32 %a4, %x
  %a6 = add i32 %a5, %x
  %a7 = add i32 %a6, %x
  %a8 = add i32 %a7, %x
  %a9 = add i32 %a8, %x
  %a10 = add i32 %a9, %x
  %a11 = add i32 %a10, %x
  %a12 = add i32 %a11, %x
  %a13 = add i32 %a12, %x
  %a14 = add i32 %a13, %x
  %a15 = add i32 %a14, %x
  %a16 = add i32 %a15, %x
  %a17 = add i32 %a16, %x
  %a18 = add i32 %a17, %x
  %a19 = add i32 %a18, %x
  %a20 = add i32 %a19, %x
  %a21 = add i32 %a20, %x
  %a22 = add i32 %a21, %x
  %a23 = add i32 %a22, %x
  %a24 = add i32 %a23, %x
  %a25 = add i32 %a24, %x
  %a26 = add i32 %a25, %x
  %a27 = add i32 %a26, %x
  %a28 = add i32 %a27, %x
  %a29 = add i32 %a28, %x
  %a30 = add i32 %a29, %x
  %a31 = add i32 %a30, %x
  %a32 = add i32 %a31, %x
  %a33 = add i32 %a32, %x
  %a34 = add i32 %a33, %x
  %a35 = add i32 %a34, %x
  %a36 = add i32 %a35, %x
  %a37 = add i32 %a36, %x
  %a38 = add i32 %a37, %x
  %a39 = add i32 %a38, %x
  %a40 = add i32 %a39, %x
  %a41 = add i32 %a40, %x
  %a42 = add i32 %a41, %x
  %a43 = add i32 %a42, %x
  %a44 = add i32 %a43, %x
  %a45 = add i32 %a44, %x
  %a46 = add i32 %a45, %x
  %a47 = add i32 %a46, %x
  %a48 = add i32 %a47, %x
  %a49 = add i32 %a48, %x
  %a50 = add i32 %a49, %x
  %a51 = add i32 %a50, %x
  %a52 = add i32 %a51, %x
  %a53 = add i32 %a52, %x
  %a54 = add i32 %a53, %x
  %a55 = add i32 %a54, %x
  %a56 = add i32 %a55, %x
  %a57 = add i32 %a56, %x
  %a58 = add i32 %a57, %x
  %a59 = add i32 %a58, %x
  %a60 = add i32 %a59, %x
  %a61 = add i32 %a60, %x
  %a62 = add i32 %a61, %x
  %a63 = add i32 %a62, %x
  %a64 = add i32 %a63, %x
  %a65 = add i32 %a64, %x
  %a66 = add i32 %a65, %x
  %a67 = add i32 %a66, %x
  %a68 = add i32 %a67, %x
  %a69 = add i32 %a68, %x
  %a70 = add i32 %a69, %x
  %a71 = add i32 %a70, %x
  %a72 = add i32 %a71, %x
  %a73 = add i32 %a72, %x
  %a74 = add i32 %a73, %x
  %a75 = add i32 %a74, %x
  %a76 = add i32 %a75, %x
  %a77 = add i32 %a76, %x
  %a78 = add i32 %a77, %x
  %a79 = add i32 %a78, %x
  %a80 = add i32 %a79, %x
  %a81 = add i32 %a80, %x
  %a82 = add i32 %a81, %x
  %a83 = add i32 %a82, %x
  %a84 = add i32 %a83, %x
  %a85 = add i32 %a84, %x
  %a86 = add i32 %a85, %x
  %a87 = add i32 %a86, %x
  %a88 = add i32 %a87, %x
  %a89 = add i32 %a88, %x
  %a90 = add i32 %a89, %x
  %a91 = add i32 %a90, %x
  %a92 = add i32 %a91, %x
  %a93 = add i32 %a92, %x
  %a94 = add i32 %a93, %x
  %a95 = add i32 %a94, %x
  %a96 = add i32 %a95, %x
  %a97 = add i32 %a96, %x
  %a98 = add i32 %a97, %x
  %a99 = add i32 %a98, %x
  %a100 = add i32 %a99, %x
  ret i32 %a100
}

; CHECK-LABEL: @call_leaf(
; CHECK-NOT: call
define i32 @call_leaf(i32 %x) {
  %r = call i32 @leaf(i32 %x)
  ret i32 %r
}

; CHECK-LABEL: @call_leaf_noreturn(
; CHECK-NOT: call i32 @leaf_noreturn
define i32 @call_leaf_noreturn(i32 %x, i1 %c) {
  %r = call i32 @leaf_noreturn(i32 %x, i1 %c)
  ret i32 %r
}

; CHECK-LABEL: @call_nonleaf(
; CHECK: call i32 @nonleaf
define i32 @call_nonleaf(i32 %x) {
  %r = call i32 @nonleaf(i32 %x)
  ret i32 %r
}

; CHECK-LABEL: @call_leaf_optsize(
; CHECK: call i32 @leaf
define i32 @call_leaf_optsize(i32 %x) optsize {
  %r = call i32 @leaf(i32 %x)
  ret i32 %r
}
