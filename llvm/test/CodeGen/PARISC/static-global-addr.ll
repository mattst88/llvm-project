; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:     -relocation-model=static -verify-machineinstrs < %s \
; RUN:     | FileCheck %s --check-prefix=STATIC
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:     -relocation-model=pic -verify-machineinstrs < %s \
; RUN:     | FileCheck %s --check-prefix=PIC
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -mcpu=pa8000 \
; RUN:     -relocation-model=static -filetype=obj < %s \
; RUN:     | llvm-readelf -r - | FileCheck %s --check-prefix=RELOC

; Static code names a global in this module by its absolute address, as gcc
; does without -fpie: ldil L% and an R% half that a load or store takes as its
; displacement, in place of a load from the linkage table.  The L% half's
; addend is rounded the way the linker rounds it, to a multiple of 8192 nearest
; the address, so fields within 4096 bytes of it share one ldil.  PIC code
; still loads the address from the linkage table.

%struct.S = type { [1021 x i32], double, double, i32 }

@s = dso_local global %struct.S zeroinitializer, align 8
@x = dso_local global i32 0, align 4
@ext = external global i32
@w = dso_local global double 0.0, align 4

define i32 @load_x() {
; STATIC-LABEL: load_x:
; STATIC:       ldil L%x, [[H:%r[0-9]+]]
; STATIC:       ldw R%x([[H]]), %r28
; PIC-LABEL:    load_x:
; PIC:          addil LT'x, %r19
; PIC:          ldw RT'x(%r1), [[A:%r[0-9]+]]
; PIC:          ldw 0([[A]]), %r28
  %v = load i32, ptr @x
  ret i32 %v
}

; A field 4084 bytes in and two past 4096 bytes: the first rounds to s, the
; others to s+8192, and those two share an ldil.
define double @fields() {
; STATIC-LABEL: fields:
; STATIC-DAG:   ldil L%s, [[H0:%r[0-9]+]]
; STATIC-DAG:   ldw R%s+4080([[H0]]),
; STATIC-DAG:   ldil L%s+8192, [[H1:%r[0-9]+]]
; STATIC-DAG:   fldd R%s+4088([[H0]]),
; STATIC-DAG:   fldd R%s+4096([[H1]]),
; STATIC-DAG:   ldw R%s+4104([[H1]]),
; STATIC-NOT:   ldil
; STATIC:       .Lfunc_end1:
  %p0 = getelementptr inbounds i8, ptr @s, i32 4080
  %p1 = getelementptr inbounds i8, ptr @s, i32 4088
  %p2 = getelementptr inbounds i8, ptr @s, i32 4096
  %p3 = getelementptr inbounds i8, ptr @s, i32 4104
  %i0 = load i32, ptr %p0
  %d1 = load double, ptr %p1
  %d2 = load double, ptr %p2
  %i3 = load i32, ptr %p3
  %f0 = sitofp i32 %i0 to double
  %f3 = sitofp i32 %i3 to double
  %a = fadd double %f0, %d1
  %b = fadd double %a, %d2
  %c = fadd double %b, %f3
  ret double %c
}

define void @store_x(i32 %v) {
; STATIC-LABEL: store_x:
; STATIC:       ldil L%x, [[H:%r[0-9]+]]
; STATIC:       stw %r26, R%x([[H]])
  store i32 %v, ptr @x
  ret void
}

; The legalizer splits an unaligned word into halfwords at constant offsets
; from the address, which join the R% half's addend while the linker rounds
; them into the L% half's: s+4094 rounds to s, s+4096 to s+8192, so each
; half needs an ldil of its own.
define i32 @unaligned() {
; STATIC-LABEL: unaligned:
; STATIC-DAG:   ldil L%s+8192, [[H1:%r[0-9]+]]
; STATIC-DAG:   ldh R%s+4096([[H1]]),
; STATIC-DAG:   ldil L%s, [[H0:%r[0-9]+]]
; STATIC-DAG:   ldh R%s+4094([[H0]]),
; STATIC:       .Lfunc_end3:
  %p = getelementptr inbounds i8, ptr @s, i32 4094
  %v = load i32, ptr %p, align 1
  ret i32 %v
}

; A double in a global aligned only to 4 cannot take R% as fldd's
; displacement, a multiple of 8, since R% keeps the address's low bits.
define double @underaligned() {
; STATIC-LABEL: underaligned:
; STATIC:       ldil L%w, [[H:%r[0-9]+]]
; STATIC:       ldo R%w([[H]]), [[A:%r[0-9]+]]
; STATIC:       fldds 0([[A]]), %fr4
  %v = load double, ptr @w, align 8
  ret double %v
}

; A global that may be defined in another module is still reached through the
; linkage table, which an executable addresses from %dp, as the linker would
; rewrite a %r19 base to.
define i32 @load_ext() {
; STATIC-LABEL: load_ext:
; STATIC:       addil LT'ext, %r27
; STATIC:       ldw RT'ext(%r1),
  %v = load i32, ptr @ext
  ret i32 %v
}

; A constant pool entry is named by its absolute address too.
define double @cp(double %x) {
; STATIC-LABEL: cp:
; STATIC:       ldil L%.LCPI6_0, [[H:%r[0-9]+]]
; STATIC:       fldd R%.LCPI6_0([[H]]),
  %r = fmul double %x, 1.234567e+00
  ret double %r
}

; Both halves name the symbol and carry its addends.
; RELOC: R_PARISC_DIR21L {{.*}} x + 0
; RELOC: R_PARISC_DIR14R {{.*}} x + 0
; RELOC: R_PARISC_DIR21L {{.*}} s + 0
; RELOC: R_PARISC_DIR21L {{.*}} s + 2000
