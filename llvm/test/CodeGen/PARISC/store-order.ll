; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mattr=+pa20 < %s | FileCheck %s
; RUN: llc -mtriple=hppa-unknown-linux-gnu < %s \
; RUN:   | FileCheck %s --check-prefix=PA11

; A sub-word store on the PA-8x00 waits for a store still going to its word, so
; the next sub-word store off a base goes to another word.  That takes the
; scheduler seeing that the accesses of a byte swap, each with an IR pointer of
; its own, are disjoint.

; CHECK-LABEL: swap2:
; CHECK:         stb {{%r[0-9]+}}, 0(%r26)
; CHECK:         stb {{%r[0-9]+}}, 4(%r26)
; CHECK:         stb {{%r[0-9]+}}, 1(%r26)
; CHECK:         stb {{%r[0-9]+}}, 5(%r26)
; CHECK:         stb {{%r[0-9]+}}, 2(%r26)
; CHECK:         stb {{%r[0-9]+}}, 6(%r26)
; CHECK:         stb {{%r[0-9]+}}, 3(%r26)
; CHECK:         stb {{%r[0-9]+}}, 7(%r26)

; PA11-LABEL: swap2:
; PA11:          stb {{%r[0-9]+}}, 0(%r26)
; PA11:          stb {{%r[0-9]+}}, 1(%r26)
; PA11:          stb {{%r[0-9]+}}, 2(%r26)
; PA11:          stb {{%r[0-9]+}}, 3(%r26)
define void @swap2(ptr %p) {
  %p1 = getelementptr i8, ptr %p, i32 1
  %p2 = getelementptr i8, ptr %p, i32 2
  %p3 = getelementptr i8, ptr %p, i32 3
  %p4 = getelementptr i8, ptr %p, i32 4
  %p5 = getelementptr i8, ptr %p, i32 5
  %p6 = getelementptr i8, ptr %p, i32 6
  %p7 = getelementptr i8, ptr %p, i32 7
  %a0 = load i8, ptr %p
  %a1 = load i8, ptr %p1
  %a2 = load i8, ptr %p2
  %a3 = load i8, ptr %p3
  store i8 %a3, ptr %p
  store i8 %a2, ptr %p1
  store i8 %a1, ptr %p2
  store i8 %a0, ptr %p3
  %b0 = load i8, ptr %p4
  %b1 = load i8, ptr %p5
  %b2 = load i8, ptr %p6
  %b3 = load i8, ptr %p7
  store i8 %b3, ptr %p4
  store i8 %b2, ptr %p5
  store i8 %b1, ptr %p6
  store i8 %b0, ptr %p7
  ret void
}

; Volatile stores stay as written.
; CHECK-LABEL: volatile:
; CHECK:         stb {{%r[0-9]+}}, 0(%r26)
; CHECK:         stb {{%r[0-9]+}}, 1(%r26)
; CHECK:         stb {{%r[0-9]+}}, 4(%r26)
define void @volatile(ptr %p, i8 %v) {
  %p1 = getelementptr i8, ptr %p, i32 1
  %p4 = getelementptr i8, ptr %p, i32 4
  store volatile i8 %v, ptr %p
  store volatile i8 %v, ptr %p1
  store volatile i8 %v, ptr %p4
  ret void
}
