; Check the Alpha shadow mapping: scale 3, offset 0x10000000000, matching
; ASAN_SHADOW_OFFSET_CONST for SANITIZER_ALPHA in
; compiler-rt/lib/asan/asan_mapping.h and GCC's TARGET_ASAN_SHADOW_OFFSET.
;
; RUN: opt < %s -passes=asan -S -mtriple=alpha-unknown-linux-gnu | FileCheck %s

define i32 @read(ptr %a) sanitize_address {
entry:
  %tmp1 = load i32, ptr %a, align 4
  ret i32 %tmp1
}
; CHECK-LABEL: @read
; CHECK: lshr {{.*}} 3
; CHECK-NEXT: or {{.*}} 1099511627776
; CHECK: ret
