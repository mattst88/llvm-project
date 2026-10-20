; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -mattr=+small-data < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -relocation-model=pic -global-isel \
; RUN:   -global-isel-abort=1 -filetype=obj < %s \
; RUN:   | llvm-readobj -r - | FileCheck %s --check-prefix=RELOC

; A thread-local variable's address is not the address of its template in
; .tdata but an offset into the running thread's block, which takes the
; tlsgd/tlsldm/gottprel/tprel sequences.  Addressing one as an ordinary global
; read the template instead -- silently for a local variable, and as a
; TLS-versus-non-TLS symbol type mismatch at link time for an imported one.
; The selector builds the same sequences the SelectionDAG path does, under
; -global-isel-abort=1 so a fallback fails the test, and small data changes
; none of them.

@g = external thread_local global i64
@l = internal thread_local global i64 5
@l32 = internal thread_local global i32 5
@ie = external thread_local(initialexec) global i64
@le = internal thread_local(localexec) global i64 7
@lef = internal thread_local(localexec) global double 7.0

declare void @use(ptr)

; The descriptor, the literal and the call share one sequence number, so the
; linker can relax the three together.
define i64 @general_dynamic() {
; CHECK-LABEL: general_dynamic:
; CHECK:      lda $16, g($29){{.*}}!tlsgd!{{[0-9]+}}
; CHECK-NEXT: ldq $27, __tls_get_addr($29){{.*}}!literal!{{[0-9]+}}
; CHECK-NEXT: jsr $26, ($27){{.*}}!lituse_tlsgd!{{[0-9]+}}
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: ldq $0, 0($0)
  %p = call ptr @llvm.threadlocal.address.p0(ptr @g)
  %v = load i64, ptr %p
  ret i64 %v
}

; RELOC:      R_ALPHA_TLSGD g
; RELOC-NEXT: R_ALPHA_LITERAL __tls_get_addr
; RELOC-NEXT: R_ALPHA_LITUSE - 0x4

; Local-dynamic adds the module-relative offset to the block __tls_get_addr
; returns, and the low half of that offset is folded into the load.
define i64 @local_dynamic() {
; CHECK-LABEL: local_dynamic:
; CHECK:      lda $16, l($29){{.*}}!tlsldm
; CHECK:      jsr $26, ($27){{.*}}!lituse_tlsldm
; CHECK-NEXT: ldgp $29, 0($26)
; CHECK-NEXT: ldah $0, l($0){{.*}}!dtprelhi
; CHECK:      ldq $0, l($0){{.*}}!dtprello
  %p = call ptr @llvm.threadlocal.address.p0(ptr @l)
  %v = load i64, ptr %p
  ret i64 %v
}

; RELOC:      R_ALPHA_TLSLDM l
; RELOC-NEXT: R_ALPHA_LITERAL __tls_get_addr
; RELOC-NEXT: R_ALPHA_LITUSE - 0x5
; RELOC:      R_ALPHA_DTPRELHI l
; RELOC-NEXT: R_ALPHA_DTPRELLO l

; And into a longword store.
define void @local_dynamic_store32(i32 %x) {
; CHECK-LABEL: local_dynamic_store32:
; CHECK:      ldah [[HI:\$[0-9]+]], l32(${{[0-9]+}}){{.*}}!dtprelhi
; CHECK:      stl {{\$[0-9]+}}, l32([[HI]]){{.*}}!dtprello
  %p = call ptr @llvm.threadlocal.address.p0(ptr @l32)
  store i32 %x, ptr %p
  ret void
}

; An address with a use other than one access is built whole.
define void @local_dynamic_escapes() {
; CHECK-LABEL: local_dynamic_escapes:
; CHECK:      ldah $0, l($0){{.*}}!dtprelhi
; CHECK-NEXT: lda $16, l($0){{.*}}!dtprello
; CHECK:      jsr $26, ($27), use
  %p = call ptr @llvm.threadlocal.address.p0(ptr @l)
  call void @use(ptr %p)
  ret void
}

; Initial-exec loads the offset from the GOT and adds the thread pointer.
; There is no low half to fold.
define i64 @initial_exec() {
; CHECK-LABEL: initial_exec:
; CHECK:      call_pal 0x9e
; CHECK-NEXT: ldq [[OFF:\$[0-9]+]], ie($29){{.*}}!gottprel
; CHECK-NEXT: addq $0, [[OFF]], $0
; CHECK-NEXT: ldq $0, 0($0)
  %p = call ptr @llvm.threadlocal.address.p0(ptr @ie)
  %v = load i64, ptr %p
  ret i64 %v
}

; RELOC: R_ALPHA_GOTTPREL ie

; Local-exec is a link-time constant offset from the thread pointer.
define i64 @local_exec() {
; CHECK-LABEL: local_exec:
; CHECK:      call_pal 0x9e
; CHECK-NEXT: ldah $0, le($0){{.*}}!tprelhi
; CHECK-NEXT: ldq $0, le($0){{.*}}!tprello
  %p = call ptr @llvm.threadlocal.address.p0(ptr @le)
  %v = load i64, ptr %p
  ret i64 %v
}

; RELOC:      R_ALPHA_TPRELHI le
; RELOC-NEXT: R_ALPHA_TPRELLO le

define void @local_exec_store_fp(double %x) {
; CHECK-LABEL: local_exec_store_fp:
; CHECK:      call_pal 0x9e
; CHECK-NEXT: ldah $0, lef($0){{.*}}!tprelhi
; CHECK-NEXT: stt $f16, lef($0){{.*}}!tprello
  %p = call ptr @llvm.threadlocal.address.p0(ptr @lef)
  store double %x, ptr %p
  ret void
}

declare ptr @llvm.threadlocal.address.p0(ptr)
