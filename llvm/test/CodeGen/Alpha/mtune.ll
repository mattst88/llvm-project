; RUN: llc -mtriple=alpha-unknown-linux-gnu -mtune=ev4 < %s \
; RUN:   | FileCheck %s --check-prefix=EV4
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mtune=ev5 < %s \
; RUN:   | FileCheck %s --check-prefix=EV4
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mtune=ev6 < %s \
; RUN:   | FileCheck %s --check-prefix=EV6
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev4 -mtune=ev6 < %s \
; RUN:   | FileCheck %s --check-prefix=NOBWX
; RUN: llc -mtriple=alpha-unknown-linux-gnu -mcpu=ev56 -mtune=ev4 < %s \
; RUN:   | FileCheck %s --check-prefix=BWX

; -mtune picks the scheduling model without changing which instructions may be
; emitted.  The in-order 21064 and 21164 issue every load before the first
; multiply, which would otherwise stall the pipe for the load latency; the
; out-of-order 21264 starts the long multiply as soon as its operands arrive
; and lets the hardware cover the remaining loads.

; EV4-LABEL: sched:
; EV4:       ldq $0, 0($16)
; EV4-NEXT:  ldq $1, 16($16)
; EV4-NEXT:  ldq $2, 24($16)
; EV4-NEXT:  ldq $3, 8($16)
; EV4-NOT:   ldq
; EV4:       mulq $0, $17, $0

; EV6-LABEL: sched:
; EV6:       ldq $0, 0($16)
; EV6-NEXT:  ldq {{\$[0-9]+}}, 16($16)
; EV6-NEXT:  mulq $0, $17, $0
; EV6-NEXT:  ldq {{\$[0-9]+}}, 24($16)
define i64 @sched(ptr %a, i64 %k) {
  %a1p = getelementptr i64, ptr %a, i64 1
  %a2p = getelementptr i64, ptr %a, i64 2
  %a3p = getelementptr i64, ptr %a, i64 3
  %a0 = load i64, ptr %a
  %a1 = load i64, ptr %a1p
  %a2 = load i64, ptr %a2p
  %a3 = load i64, ptr %a3p
  %m0 = mul i64 %a0, %k
  %m1 = xor i64 %a1, %k
  %m2 = mul i64 %a2, %a3
  %m3 = add i64 %a3, %k
  %s0 = add i64 %m0, %m1
  %s1 = add i64 %m2, %m3
  %s = add i64 %s0, %s1
  ret i64 %s
}

; Which instructions exist is -mcpu's business alone.  Tuning for a processor
; that has BWX does not license a stb on one that does not, and tuning for one
; that lacks it does not withdraw the stb from one that has it.

; NOBWX-LABEL: byte:
; NOBWX:       mskbl
; NOBWX:       stq_u
; NOBWX-NOT:   stb

; BWX-LABEL: byte:
; BWX:       stb $17, 0($16)
; BWX-NOT:   stq_u
define void @byte(ptr %p, i8 %x) {
  store i8 %x, ptr %p
  ret void
}
