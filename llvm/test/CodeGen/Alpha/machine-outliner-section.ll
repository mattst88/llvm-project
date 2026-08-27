; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 < %s \
; RUN:   | FileCheck %s --check-prefixes=CHECK,NOFS
; RUN: llc -verify-machineinstrs -mtriple=alpha-unknown-linux-gnu -mcpu=ev6 \
; RUN:   -function-sections < %s | FileCheck %s --check-prefixes=CHECK,FS

; The outlined call is a bsr, which reaches 4 MiB, and the module text size
; limit only keeps that in range while the linker keeps a caller next to the
; outlined function.  GNU ld's default script gathers .text.unlikely*,
; .text.*_unlikely, .text.exit*, .text.startup*, .text.hot* and .text.sorted.*
; from every input object ahead of the ordinary text, where the outlined
; function goes.  Linking librustc_driver.so moved rustc's cold minsize
; functions tens of megabytes away from their outlined code, and the link
; failed with "relocation truncated to fit: BRADDR".  So a function the linker
; would move is not outlined from.

; Ordinary functions still are, with or without function sections.
; CHECK-LABEL: plain_a:
; CHECK: bsr $23, OUTLINED_FUNCTION_{{[0-9]+}}
; CHECK-LABEL: plain_b:
; CHECK: bsr $23, OUTLINED_FUNCTION_{{[0-9]+}}

define i64 @plain_a(i64 %a, i64 %b) minsize {
  %x = add i64 %a, %b
  %y = xor i64 %x, %a
  %z = and i64 %y, %b
  %w = mul i64 %z, %x
  %v = sub i64 %w, %y
  ret i64 %v
}
define i64 @plain_b(i64 %a, i64 %b) minsize {
  %x = add i64 %a, %b
  %y = xor i64 %x, %a
  %z = and i64 %y, %b
  %w = mul i64 %z, %x
  %v = sub i64 %w, %y
  ret i64 %v
}

; A cold function gets the "unlikely" section prefix, .text.unlikely. or
; .text.unlikely.<name>, and is moved in both cases.  So is a hot one.
; CHECK: .section .text.unlikely.
; CHECK-LABEL: cold_a:
; CHECK-NOT: bsr
; CHECK: ret
; CHECK-LABEL: cold_b:
; CHECK-NOT: bsr
; CHECK: ret
; CHECK: .section .text.hot.
; CHECK-LABEL: hot_a:
; CHECK-NOT: bsr
; CHECK: ret
; CHECK-LABEL: hot_b:
; CHECK-NOT: bsr
; CHECK: ret

define i64 @cold_a(i64 %a, i64 %b) minsize cold {
  %x = sub i64 %a, %b
  %y = xor i64 %x, %a
  %z = and i64 %y, %b
  %w = mul i64 %z, %x
  %v = add i64 %w, %y
  ret i64 %v
}
define i64 @cold_b(i64 %a, i64 %b) minsize cold {
  %x = sub i64 %a, %b
  %y = xor i64 %x, %a
  %z = and i64 %y, %b
  %w = mul i64 %z, %x
  %v = add i64 %w, %y
  ret i64 %v
}
define i64 @hot_a(i64 %a, i64 %b) minsize hot {
  %x = or i64 %a, %b
  %y = xor i64 %x, %a
  %z = and i64 %y, %b
  %w = mul i64 %z, %x
  %v = add i64 %w, %y
  ret i64 %v
}
define i64 @hot_b(i64 %a, i64 %b) minsize hot {
  %x = or i64 %a, %b
  %y = xor i64 %x, %a
  %z = and i64 %y, %b
  %w = mul i64 %z, %x
  %v = add i64 %w, %y
  ret i64 %v
}

; With function sections the name decides: .text.x_unlikely and .text.startup.x
; are moved.  Without them both functions are in .text and are outlined from.
; CHECK-LABEL: x_unlikely:
; NOFS: bsr $23, OUTLINED_FUNCTION_{{[0-9]+}}
; FS-NOT: bsr
; FS: ret
; CHECK-LABEL: startup.x:
; NOFS: bsr $23, OUTLINED_FUNCTION_{{[0-9]+}}
; FS-NOT: bsr
; FS: ret

define i64 @x_unlikely(i64 %a, i64 %b) minsize {
  %x = and i64 %a, %b
  %y = xor i64 %x, %a
  %z = or i64 %y, %b
  %w = mul i64 %z, %x
  %v = add i64 %w, %y
  ret i64 %v
}
define i64 @"startup.x"(i64 %a, i64 %b) minsize {
  %x = and i64 %a, %b
  %y = xor i64 %x, %a
  %z = or i64 %y, %b
  %w = mul i64 %z, %x
  %v = add i64 %w, %y
  ret i64 %v
}
