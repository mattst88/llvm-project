; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 < %s | FileCheck %s
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -disable-early-taildup < %s \
; RUN:   | FileCheck %s --check-prefix=LATE
; RUN: llc -mtriple=alpha-unknown-linux-gnu -O2 -disable-early-taildup \
; RUN:   -alpha-tail-merge-computed-goto < %s | FileCheck %s --check-prefix=MERGE

; A computed-goto interpreter keeps its tails unmerged.  Tail duplication gives
; each handler its own copy of the dispatch, an indirect jump the EV6/EV7
; predicts by its address; merging the identical tails back together leaves a
; few shared jumps that mispredict whenever their handlers' successors differ.
; Reduced from CPython's _PyEval_EvalFrameDefault.
;
; The dispatch is copied into every handler before register allocation; the
; copies made after it, which LATE checks, leave out some, and only those are
; identical enough for tail merging to fold.

; CHECK-LABEL: interp:
; CHECK-COUNT-17: jmp $31, (${{[0-9]+}}), 0
; CHECK-NOT:   jmp
; CHECK-LABEL: .Lfunc_end0:

; LATE-LABEL: interp:
; LATE-COUNT-12: jmp $31, ($0), 0
; LATE-NOT:   jmp
; LATE-LABEL: .Lfunc_end0:

; MERGE-LABEL: interp:
; MERGE-COUNT-4: jmp $31, ($0), 0
; MERGE-NOT:   jmp
; MERGE-LABEL: .Lfunc_end0:

@targets = constant [17 x ptr] [ptr blockaddress(@interp, %h_TO_BOOL), ptr blockaddress(@interp, %h_UNARY_NOT), ptr blockaddress(@interp, %h_WITH_EXCEPT_START), ptr blockaddress(@interp, %h_STORE_DEREF), ptr blockaddress(@interp, %h_STORE_FAST), ptr blockaddress(@interp, %h_STORE_FAST_LOAD_FAST), ptr blockaddress(@interp, %h_STORE_FAST_STORE_FAST), ptr blockaddress(@interp, %h_STORE_GLOBAL), ptr blockaddress(@interp, %h_SWAP), ptr blockaddress(@interp, %h_YIELD_VALUE), ptr blockaddress(@interp, %h_BINARY_OP_EXTEND), ptr blockaddress(@interp, %h_TO_BOOL_ALWAYS_TRUE), ptr blockaddress(@interp, %h_TO_BOOL_BOOL), ptr blockaddress(@interp, %h_TO_BOOL_INT), ptr blockaddress(@interp, %h_TO_BOOL_LIST), ptr blockaddress(@interp, %h_TO_BOOL_NONE), ptr blockaddress(@interp, %h_TO_BOOL_STR)]

define ptr @interp(ptr %tstate, ptr %frame, i32 %throwflag) {
entry:
  br label %indirectgoto

h_BINARY_OP_EXTEND:
  br label %indirectgoto

h_STORE_DEREF:
  br label %indirectgoto

h_STORE_FAST:
  br label %indirectgoto

h_STORE_FAST_LOAD_FAST:
  br label %indirectgoto

h_STORE_FAST_STORE_FAST:
  br label %indirectgoto

h_STORE_GLOBAL:
  br label %indirectgoto

h_SWAP:
  br label %indirectgoto

h_TO_BOOL:
  br label %indirectgoto

h_TO_BOOL_ALWAYS_TRUE:
  br label %indirectgoto

h_TO_BOOL_BOOL:
  br label %indirectgoto

h_TO_BOOL_INT:
  br label %indirectgoto

h_TO_BOOL_LIST:
  br label %indirectgoto

h_TO_BOOL_NONE:
  br label %indirectgoto

h_TO_BOOL_STR:
  br label %indirectgoto

h_UNARY_NOT:
  br label %indirectgoto

h_WITH_EXCEPT_START:
  ret ptr null

h_YIELD_VALUE:
  %0 = trunc i32 %oparg.0 to i8
  store i8 %0, ptr %tstate, align 1
  %retval13715.sroa.0.0.copyload = load i64, ptr %1, align 8
  store i64 %retval13715.sroa.0.0.copyload, ptr null, align 8
  br label %indirectgoto

indirectgoto:
  %1 = phi ptr [ null, %entry ], [ null, %h_BINARY_OP_EXTEND ], [ %tstate, %h_YIELD_VALUE ], [ null, %h_STORE_GLOBAL ], [ null, %h_TO_BOOL ], [ null, %h_STORE_FAST_LOAD_FAST ], [ null, %h_STORE_FAST_STORE_FAST ], [ %tstate, %h_TO_BOOL_BOOL ], [ %tstate, %h_SWAP ], [ null, %h_TO_BOOL_ALWAYS_TRUE ], [ %tstate, %h_UNARY_NOT ], [ null, %h_STORE_DEREF ], [ null, %h_STORE_FAST ], [ %tstate, %h_TO_BOOL_STR ], [ %tstate, %h_TO_BOOL_NONE ], [ null, %h_TO_BOOL_LIST ], [ %tstate, %h_TO_BOOL_INT ]
  %oparg.0 = phi i32 [ 0, %entry ], [ 1, %h_BINARY_OP_EXTEND ], [ 0, %h_YIELD_VALUE ], [ 0, %h_STORE_GLOBAL ], [ 0, %h_TO_BOOL ], [ 0, %h_STORE_FAST_LOAD_FAST ], [ 0, %h_STORE_FAST_STORE_FAST ], [ 0, %h_TO_BOOL_BOOL ], [ 0, %h_SWAP ], [ 0, %h_TO_BOOL_ALWAYS_TRUE ], [ 0, %h_UNARY_NOT ], [ 0, %h_STORE_DEREF ], [ 0, %h_STORE_FAST ], [ 0, %h_TO_BOOL_STR ], [ 0, %h_TO_BOOL_NONE ], [ 0, %h_TO_BOOL_LIST ], [ 0, %h_TO_BOOL_INT ]
  indirectbr ptr null, [label %h_TO_BOOL, label %h_UNARY_NOT, label %h_WITH_EXCEPT_START, label %h_STORE_DEREF, label %h_STORE_FAST, label %h_STORE_FAST_LOAD_FAST, label %h_STORE_FAST_STORE_FAST, label %h_STORE_GLOBAL, label %h_SWAP, label %h_YIELD_VALUE, label %h_BINARY_OP_EXTEND, label %h_TO_BOOL_ALWAYS_TRUE, label %h_TO_BOOL_BOOL, label %h_TO_BOOL_INT, label %h_TO_BOOL_LIST, label %h_TO_BOOL_NONE, label %h_TO_BOOL_STR]
}
