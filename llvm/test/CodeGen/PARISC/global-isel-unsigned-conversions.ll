; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; An unsigned conversion is built from the signed one.

; Narrow, a word below 0x43300000 is the double 2^52 + x; take 2^52 away.
; Wide, the word zero-extended is a doubleword fcnvxf takes.
; CHECK-LABEL:  u32_f64:
; NARROW:         ldil 550400, [[M:%r[0-9]+]]
; NARROW-NEXT:    stw [[M]], -16(%r30)
; NARROW-NEXT:    stw %r26, -12(%r30)
; NARROW-NEXT:    fldds -16(%r30), [[B:%fr[0-9]+]]
; NARROW:         fldds -16(%r30), [[K:%fr[0-9]+]]
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fsub,dbl [[B]], [[K]], %fr4
; WIDE:           extrd,u %r26, 63, 32, [[Z:%r[0-9]+]]
; WIDE-NEXT:      std [[Z]], -[[#O:]](%r30)
; WIDE-NEXT:      fldd -[[#O]](%r30), [[B:%fr[0-9]+]]
; WIDE-NEXT:      fcnvxf,dbl,dbl [[B]], %fr4
define double @u32_f64(i32 %x) {
  %r = uitofp i32 %x to double
  ret double %r
}

; CHECK-LABEL:  u32_f32:
; NARROW:         fsub,dbl
; NARROW-NEXT:    bv %r0(%r2)
; NARROW-NEXT:    fcnvff,dbl,sgl {{%fr[0-9]+}}, %fr4L
; WIDE:           extrd,u %r26, 63, 32,
; WIDE:           fcnvxf,dbl,sgl {{%fr[0-9]+}}, %fr4L
define float @u32_f32(i32 %x) {
  %r = uitofp i32 %x to float
  ret float %r
}

; Narrow, a doubleword goes out of line.  Wide, one at or above 2^63 is halved
; keeping its low bit, converted, and doubled.
; CHECK-LABEL:  u64_f64:
; NARROW:         bl __floatundidf, %r2
; WIDE:           fldd -56(%r30), [[SMALL:%fr[0-9]+]]
; WIDE-NEXT:      extrd,u %r26, 63, 1, [[LSB:%r[0-9]+]]
; WIDE-NEXT:      extrd,u %r26, 62, 63, [[HALF:%r[0-9]+]]
; WIDE-NEXT:      or [[HALF]], [[LSB]], [[H:%r[0-9]+]]
; WIDE:           cmpb,*<{{(,n)?}} %r26,
; WIDE-NEXT:      fldd -64(%r30), [[LARGE:%fr[0-9]+]]
; WIDE:           fcnvxf,dbl,dbl [[LARGE]], %fr4
; WIDE-NEXT:      fadd,dbl %fr4, %fr4, %fr4
; WIDE:           fcnvxf,dbl,dbl [[SMALL]], %fr4
define double @u64_f64(i64 %x) {
  %r = uitofp i64 %x to double
  ret double %r
}

; CHECK-LABEL:  u64_f32:
; NARROW:         bl __floatundisf, %r2
; WIDE:           fldd -56(%r30), [[SMALL:%fr[0-9]+]]
; WIDE:           fldd -64(%r30), [[LARGE:%fr[0-9]+]]
; WIDE:           fcnvxf,dbl,sgl [[LARGE]], %fr4L
; WIDE-NEXT:      fadd,sgl %fr4L, %fr4L, %fr4L
; WIDE:           fcnvxf,dbl,sgl [[SMALL]], %fr4L
define float @u64_f32(i64 %x) {
  %r = uitofp i64 %x to float
  ret float %r
}

; At or above 2^31, 2^31 is taken away before the signed conversion and the
; top bit put back after.  2^31 is 0x4f000000 as a float.
; CHECK-LABEL:  f32_u32:
; CHECK:          fcnvfxt,sgl,sgl %fr4L,
; CHECK:          ldil 647168,
; CHECK:          fsub,sgl %fr4L, [[K:%fr[0-9]+L]], [[D:%fr[0-9]+L]]
; CHECK:          fcnvfxt,sgl,sgl [[D]],
; CHECK:          fcmp,sgl,!>= %fr4L, [[K]]
; CHECK:          xor {{%r[0-9]+}}, {{%r[0-9]+}}, %r28
define i32 @f32_u32(float %x) {
  %r = fptoui float %x to i32
  ret i32 %r
}

; 2^31 is 0x41e00000_00000000 as a double.
; CHECK-LABEL:  f64_u32:
; CHECK:          ldil 539648,
; CHECK:          fcmp,dbl,!>=
; CHECK:          xor {{%r[0-9]+}}, {{%r[0-9]+}}, %r28
define i32 @f64_u32(double %x) {
  %r = fptoui double %x to i32
  ret i32 %r
}

; 2^63 is 0x5f000000 as a float and 0x43e00000_00000000 as a double.
; CHECK-LABEL:  f32_u64:
; NARROW:         bl __fixunssfdi, %r2
; WIDE:           fcnvfxt,sgl,dbl %fr4L,
; WIDE:           ldil 778240,
; WIDE:           fcmp,sgl,!>=
; WIDE:           depd,z {{%r[0-9]+}}, 31, 32,
; WIDE:           xor {{%r[0-9]+}}, {{%r[0-9]+}}, %r28
define i64 @f32_u64(float %x) {
  %r = fptoui float %x to i64
  ret i64 %r
}

; CHECK-LABEL:  f64_u64:
; NARROW:         bl __fixunsdfdi, %r2
; WIDE:           ldil 556032,
; WIDE:           fcmp,dbl,!>=
; WIDE:           xor {{%r[0-9]+}}, {{%r[0-9]+}}, %r28
define i64 @f64_u64(double %x) {
  %r = fptoui double %x to i64
  ret i64 %r
}
