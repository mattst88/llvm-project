; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s --check-prefix=NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -verify-machineinstrs < %s | FileCheck %s --check-prefix=WIDE
; RUN: llc -mtriple=hppa-unknown-linux-gnu -verify-machineinstrs -global-isel \
; RUN:   -global-isel-abort=1 < %s | FileCheck %s --check-prefix=NARROW

; A return value too wide for %r28/%r29 is demoted to a hidden sret pointer,
; passed in %r28 as gcc passes a struct-return buffer, so the first real
; argument still goes in %r26.  These used to abort with "unable to allocate
; function return".
; GlobalISel does the same for a libcall such as __fixdfti, which has no call
; from the IR to have been demoted already.

; NARROW-LABEL: conv:
; NARROW: copy %r28, [[BUF:%r[0-9]+]]
; NARROW: bl __fixdfti, %r2
; NARROW: stw {{%r[0-9]+}}, 12([[BUF]])
define i128 @conv(double %a) {
  %r = fptosi double %a to i128
  ret i128 %r
}

declare i128 @g128(i32)

; NARROW-LABEL: call128:
; NARROW-DAG: ldo 1(%r0), %r26
; NARROW-DAG: ldo {{-?[0-9]+}}(%r30), %r28
; NARROW-DAG: bl g128, %r2
define i128 @call128() {
  %r = call i128 @g128(i32 1)
  ret i128 %r
}

declare i256 @g256(i64)

; WIDE-LABEL: call256:
; WIDE-DAG: ldo 1(%r0), %r26
; WIDE-DAG: ldo {{-?[0-9]+}}(%r30), %r28
; WIDE-DAG: b,l g256, %r2
define i256 @call256() {
  %r = call i256 @g256(i64 1)
  ret i256 %r
}
