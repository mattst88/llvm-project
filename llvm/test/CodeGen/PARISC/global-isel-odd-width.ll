; RUN: llc -mtriple=hppa-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,NARROW
; RUN: llc -mtriple=hppa64-unknown-linux-gnu -global-isel -global-isel-abort=1 \
; RUN:   -verify-machineinstrs < %s | FileCheck %s --check-prefixes=CHECK,WIDE

; An integer of no power-of-two width, an i40 or an i72, legalizes as the
; SelectionDAG path lowers it: its memory as a power-of-two access and the
; rest, and its arithmetic in the next power-of-two width, a register's or
; two.  A conversion to or from one is the libcall of that width.

; CHECK-LABEL: add_i40:
; CHECK-DAG:   ldw 0(%r26),
; CHECK-DAG:   ldb 4(%r26),
; CHECK-DAG:   ldw 0(%r25),
; CHECK-DAG:   ldb 4(%r25),
; CHECK:       stw {{%r[0-9]+}}, 0(%r26)
; CHECK:       stb {{%r[0-9]+}}, 4(%r26)
define void @add_i40(ptr %p, ptr %q) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %x = add i40 %a, %b
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: addc_i40:
define void @addc_i40(ptr %p) {
  %a = load i40, ptr %p
  %x = xor i40 %a, 1099511627775
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: add_i72:
; NARROW-DAG:  ldw 0(%r26),
; NARROW-DAG:  ldw 4(%r26),
; WIDE-DAG:    ldd 0(%r26),
; CHECK-DAG:   ldb 8(%r26),
; NARROW:      stw {{%r[0-9]+}}, 4(%r26)
; NARROW:      stw {{%r[0-9]+}}, 0(%r26)
; WIDE:        std {{%r[0-9]+}}, 0(%r26)
; CHECK:       stb {{%r[0-9]+}}, 8(%r26)
define void @add_i72(ptr %p, ptr %q) {
  %a = load i72, ptr %p
  %b = load i72, ptr %q
  %x = add i72 %a, %b
  store i72 %x, ptr %p
  ret void
}


; CHECK-LABEL: uaddo_i40:
define i1 @uaddo_i40(ptr %p, ptr %q) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %r = call {i40, i1} @llvm.uadd.with.overflow.i40(i40 %a, i40 %b)
  %x = extractvalue {i40, i1} %r, 0
  %o = extractvalue {i40, i1} %r, 1
  store i40 %x, ptr %p
  ret i1 %o
}


; CHECK-LABEL: lshr_i72:
define void @lshr_i72(ptr %p, ptr %q) {
  %a = load i72, ptr %p
  %b = load i72, ptr %q
  %x = lshr i72 %a, %b
  store i72 %x, ptr %p
  ret void
}


; CHECK-LABEL: mul_i40:
define void @mul_i40(ptr %p, ptr %q) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %x = mul i40 %a, %b
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: smulo_i40:
define i1 @smulo_i40(ptr %p, ptr %q) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %r = call {i40, i1} @llvm.smul.with.overflow.i40(i40 %a, i40 %b)
  %x = extractvalue {i40, i1} %r, 0
  %o = extractvalue {i40, i1} %r, 1
  store i40 %x, ptr %p
  ret i1 %o
}


; CHECK-LABEL: udiv_i40:
; CHECK:       {{bl|b,l}} __udivdi3, %r2
define void @udiv_i40(ptr %p, ptr %q) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %x = udiv i40 %a, %b
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: usubsat_i40:
define void @usubsat_i40(ptr %p, ptr %q) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %x = call i40 @llvm.usub.sat.i40(i40 %a, i40 %b)
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: icmp_i72:
define i1 @icmp_i72(ptr %p, ptr %q) {
  %a = load i72, ptr %p
  %b = load i72, ptr %q
  %c = icmp slt i72 %a, %b
  ret i1 %c
}


; CHECK-LABEL: select_i40:
define void @select_i40(ptr %p, ptr %q, i1 %c) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %x = select i1 %c, i40 %a, i40 %b
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: bswap_i48:
define void @bswap_i48(ptr %p) {
  %a = load i48, ptr %p
  %x = call i48 @llvm.bswap.i48(i48 %a)
  store i48 %x, ptr %p
  ret void
}


; CHECK-LABEL: fshl_i40:
define void @fshl_i40(ptr %p, ptr %q) {
  %a = load i40, ptr %p
  %b = load i40, ptr %q
  %x = call i40 @llvm.fshl.i40(i40 %a, i40 %b, i40 3)
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: phi_i40:
define void @phi_i40(ptr %p, ptr %q, i1 %c) {
entry:
  %a = load i40, ptr %p
  br i1 %c, label %then, label %join
then:
  %b = load i40, ptr %q
  br label %join
join:
  %x = phi i40 [ %a, %entry ], [ %b, %then ]
  store i40 %x, ptr %q
  ret void
}


; CHECK-LABEL: freeze_i40:
define void @freeze_i40(ptr %p) {
  %a = load i40, ptr %p
  %x = freeze i40 %a
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: sitofp_i40:
; NARROW:      bl __floatdidf, %r2
; WIDE:        fcnvxf,dbl,dbl
define double @sitofp_i40(ptr %p) {
  %a = load i40, ptr %p
  %x = sitofp i40 %a to double
  ret double %x
}


; CHECK-LABEL: uitofp_i72:
; CHECK:       {{bl|b,l}} __floatuntidf, %r2
define double @uitofp_i72(ptr %p) {
  %a = load i72, ptr %p
  %x = uitofp i72 %a to double
  ret double %x
}


; CHECK-LABEL: fptosi_i40:
; NARROW:      bl __fixdfdi, %r2
; WIDE:        fcnvfxt,dbl,dbl
define void @fptosi_i40(double %d, ptr %p) {
  %x = fptosi double %d to i40
  store i40 %x, ptr %p
  ret void
}


; CHECK-LABEL: fptoui_i72:
; CHECK:       {{bl|b,l}} __fixunsdfti, %r2
define void @fptoui_i72(double %d, ptr %p) {
  %x = fptoui double %d to i72
  store i72 %x, ptr %p
  ret void
}

declare {i40, i1} @llvm.uadd.with.overflow.i40(i40, i40)
declare {i40, i1} @llvm.smul.with.overflow.i40(i40, i40)
declare i40 @llvm.usub.sat.i40(i40, i40)
declare i48 @llvm.bswap.i48(i48)
declare i40 @llvm.fshl.i40(i40, i40, i40)
