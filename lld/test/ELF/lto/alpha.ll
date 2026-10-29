; REQUIRES: alpha
;; Test we can infer the e_machine value EM_ALPHA from a bitcode file.

; RUN: llvm-as %s -o %t.bc
; RUN: ld.lld %t.bc -o %t
; RUN: llvm-readobj -h %t | FileCheck %s

; CHECK:   Class: 64-bit
; CHECK:   DataEncoding: LittleEndian
; CHECK: Machine: EM_ALPHA

target datalayout = "e-m:e-p:64:64-i64:64-i128:128-n64-S128"
target triple = "alpha-unknown-linux-gnu"

define void @_start() {
  ret void
}
