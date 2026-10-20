; RUN: llc -mtriple=alpha-unknown-linux-gnu < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -stop-after=finalize-isel < %s \
; RUN:   | FileCheck %s --check-prefix=MIR
; RUN: llc -mtriple=alpha-unknown-linux-gnu -stop-after=post-ra-pseudos \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefix=EXPANDED

; The node has to be built as a memory node: selection reads the memory operand
; back off it to give to the instruction, so building it as a plain node left
; the instruction carrying whatever followed the node in memory.  It reads the
; one or two quadwords the field falls in before writing them back, so the
; operand describes a load as well as a store and covers both of them.
; MIR: RMW_USTORE {{.*}} :: (load store (s128), align 8)
; MIR: RMW_USTORE {{.*}} :: (load store (s128), align 8)

; A misaligned store reads the quadwords its field falls in, splices the field
; in and writes them back.  Two such stores can fall in one quadword, so the
; reads of one must not be hoisted above the write-backs of the other -- which
; is exactly what the DAG scheduler does with the pieces written out
; separately.  Being one instruction until register allocation is not enough on
; its own either, so the expansion leaves a bundle behind.

; CHECK-LABEL: two_stores:
; CHECK:      ldq_u [[A:\$[0-9]+]], 0([[P:\$[0-9]+]])
; CHECK:      stq_u {{\$[0-9]+}}, 7([[P]])
; CHECK:      stq_u [[A]], 0([[P]])
; CHECK:      ldq_u
; CHECK:      stq_u
; CHECK:      stq_u
;
; EXPANDED-LABEL: name: two_stores
; EXPANDED:      BUNDLE
; EXPANDED-SAME: {
; Each piece says the one aligned quadword it touches, not the pair the pseudo
; covered and not the misaligned field the source asked for: ldq_u and stq_u
; mask the low three bits of the address in hardware.
; EXPANDED:        LDQ_Um {{.*}} :: (load (s64))
; EXPANDED-NOT:  }
; EXPANDED:        STQ_Um {{.*}} :: (store (s64))
; EXPANDED:      }
define void @two_stores(ptr %p, ptr %q, i64 %a, i64 %b) {
  store i64 %a, ptr %p, align 1
  store i64 %b, ptr %q, align 1
  ret void
}

; A volatile misaligned store must still be volatile once it is expanded --
; dropping the memory operands would lose that, and with it the guarantee that
; the access is not moved or duplicated.
; EXPANDED-LABEL: name: volatile_store
; EXPANDED:      BUNDLE
; EXPANDED:        LDQ_Um {{.*}} :: (volatile load (s64))
; EXPANDED:        STQ_Um {{.*}} :: (volatile store (s64))
define void @volatile_store(ptr %p, i64 %a) {
  store volatile i64 %a, ptr %p, align 1
  ret void
}

; Two misaligned quadwords eight bytes apart span three quadwords, and the one
; in the middle is written whole: storing them together reads and merges only
; the two at the ends, in one bundle, which writes the high end first.
; MIR-LABEL: name: adjacent
; MIR:       RMW_USTORE16 %1, %2, %0, 0 :: (load store (s192), align 8)
; MIR-NOT:   RMW_USTORE
; EXPANDED-LABEL: name: adjacent
; EXPANDED:      BUNDLE
; EXPANDED-SAME: {
; EXPANDED:        LDQ_Um {{.*}}, 0 :: (load (s64))
; EXPANDED-NEXT:   LDQ_Um {{.*}}, 15 :: (load (s64))
; EXPANDED-NOT:  }
; EXPANDED:        STQ_Um {{.*}}, 15 :: (store (s64))
; EXPANDED-NOT:  }
; EXPANDED:        STQ_Um {{.*}}, 8 :: (store (s64))
; EXPANDED-NOT:  }
; EXPANDED:        STQ_Um {{.*}}, 0 :: (store (s64))
; EXPANDED-NEXT: }
define void @adjacent(ptr %p, i64 %a, i64 %b) {
  %q = getelementptr i8, ptr %p, i64 8
  store i64 %a, ptr %p, align 1
  store i64 %b, ptr %q, align 1
  ret void
}

; The values go to their own quadwords whichever store comes first.
; MIR-LABEL: name: reversed
; MIR:       RMW_USTORE16 %1, %2, %0, 0
define void @reversed(ptr %p, i64 %a, i64 %b) {
  %q = getelementptr i8, ptr %p, i64 8
  store i64 %b, ptr %q, align 1
  store i64 %a, ptr %p, align 1
  ret void
}

; Volatile stores are made as written, and stores sixteen bytes apart share no
; quadword.
; MIR-LABEL: name: volatile_pair
; MIR-COUNT-2: RMW_USTORE %
; MIR-LABEL: name: apart
; MIR-COUNT-2: RMW_USTORE %
define void @volatile_pair(ptr %p, i64 %a, i64 %b) {
  %q = getelementptr i8, ptr %p, i64 8
  store volatile i64 %a, ptr %p, align 1
  store volatile i64 %b, ptr %q, align 1
  ret void
}

define void @apart(ptr %p, i64 %a, i64 %b) {
  %q = getelementptr i8, ptr %p, i64 16
  store i64 %a, ptr %p, align 1
  store i64 %b, ptr %q, align 1
  ret void
}

; The second store writes a value loaded after the first, so the two cannot be
; made at once, though alias analysis hangs both off the same chain.
; MIR-LABEL: name: dependent
; MIR-COUNT-2: RMW_USTORE {{(killed )?}}%
define void @dependent(ptr %p, i64 %a) {
  %pm4 = getelementptr i8, ptr %p, i64 -4
  %p8 = getelementptr i8, ptr %p, i64 8
  store i64 %a, ptr %p, align 1
  %v = load i64, ptr %pm4, align 1
  store i64 %v, ptr %p8, align 1
  ret void
}
