; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -parisc-dup-dispatch-max-size=0 < %s | FileCheck %s
; RUN: llc -mtriple=hppa2.0-unknown-linux-gnu -O2 -tail-merge-size=3 -parisc-dup-dispatch-max-size=0 < %s \
; RUN:   | FileCheck %s --check-prefix=MERGE

; A computed-goto interpreter keeps its tails unmerged.  Tail duplication gives
; each handler its own copy of the dispatch, an indirect branch the PA-8900
; predicts by its address; merging the identical tails back together leaves a
; few shared branches that mispredict whenever their handlers' successors
; differ.  Reduced from CPython's _PyEval_EvalFrameDefault.

; CHECK-LABEL: interp:
; CHECK-COUNT-13: bv,n
; CHECK-NOT:   bv,n
; CHECK-LABEL: .Lfunc_end0:

; MERGE-LABEL: interp:
; MERGE-COUNT-6: bv,n
; MERGE-NOT:   bv,n
; MERGE-LABEL: .Lfunc_end0:

@targets = constant [17 x ptr] [ptr blockaddress(@interp, %h_STORE_SUBSCR), ptr blockaddress(@interp, %h_TO_BOOL), ptr blockaddress(@interp, %h_UNARY_NOT), ptr blockaddress(@interp, %h_BINARY_OP), ptr blockaddress(@interp, %h_SWAP), ptr blockaddress(@interp, %h_UNPACK_SEQUENCE), ptr blockaddress(@interp, %h_STORE_SUBSCR_DICT), ptr blockaddress(@interp, %h_STORE_SUBSCR_LIST_INT), ptr blockaddress(@interp, %h_TO_BOOL_ALWAYS_TRUE), ptr blockaddress(@interp, %h_TO_BOOL_BOOL), ptr blockaddress(@interp, %h_TO_BOOL_INT), ptr blockaddress(@interp, %h_TO_BOOL_LIST), ptr blockaddress(@interp, %h_TO_BOOL_NONE), ptr blockaddress(@interp, %h_TO_BOOL_STR), ptr blockaddress(@interp, %h_UNPACK_SEQUENCE_LIST), ptr blockaddress(@interp, %h_UNPACK_SEQUENCE_TUPLE), ptr blockaddress(@interp, %h_UNPACK_SEQUENCE_TWO_TUPLE)]

define ptr @interp(ptr %tstate, ptr %frame, i32 %throwflag) {
entry:
  br label %indirectgoto

h_BINARY_OP:
  br label %indirectgoto

h_STORE_SUBSCR:
  ret ptr null

h_STORE_SUBSCR_DICT:
  br label %indirectgoto

h_STORE_SUBSCR_LIST_INT:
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

h_UNPACK_SEQUENCE:
  br label %indirectgoto

h_UNPACK_SEQUENCE_LIST:
  br label %indirectgoto

h_UNPACK_SEQUENCE_TUPLE:
  br label %indirectgoto

h_UNPACK_SEQUENCE_TWO_TUPLE:
  %pc.next = getelementptr i8, ptr %pc, i32 4
  %slot = getelementptr i8, ptr %0, i32 -4
  %tos = load i32, ptr %slot, align 4
  br label %indirectgoto

indirectgoto:
  %0 = phi ptr [ null, %entry ], [ null, %h_BINARY_OP ], [ %tstate, %h_TO_BOOL_BOOL ], [ null, %h_SWAP ], [ null, %h_UNPACK_SEQUENCE_TWO_TUPLE ], [ null, %h_UNPACK_SEQUENCE_TUPLE ], [ null, %h_UNPACK_SEQUENCE_LIST ], [ null, %h_TO_BOOL ], [ null, %h_UNPACK_SEQUENCE ], [ null, %h_TO_BOOL_ALWAYS_TRUE ], [ null, %h_UNARY_NOT ], [ null, %h_STORE_SUBSCR_LIST_INT ], [ null, %h_STORE_SUBSCR_DICT ], [ null, %h_TO_BOOL_STR ], [ null, %h_TO_BOOL_NONE ], [ null, %h_TO_BOOL_LIST ], [ %0, %h_TO_BOOL_INT ]
  %pc = phi ptr [ null, %entry ], [ %tstate, %h_BINARY_OP ], [ null, %h_TO_BOOL_BOOL ], [ null, %h_SWAP ], [ %pc.next, %h_UNPACK_SEQUENCE_TWO_TUPLE ], [ null, %h_UNPACK_SEQUENCE_TUPLE ], [ null, %h_UNPACK_SEQUENCE_LIST ], [ %pc, %h_TO_BOOL ], [ %tstate, %h_UNPACK_SEQUENCE ], [ null, %h_TO_BOOL_ALWAYS_TRUE ], [ null, %h_UNARY_NOT ], [ %tstate, %h_STORE_SUBSCR_LIST_INT ], [ null, %h_STORE_SUBSCR_DICT ], [ null, %h_TO_BOOL_STR ], [ null, %h_TO_BOOL_NONE ], [ null, %h_TO_BOOL_LIST ], [ null, %h_TO_BOOL_INT ]
  %op = phi i32 [ 0, %entry ], [ 0, %h_BINARY_OP ], [ 0, %h_TO_BOOL_BOOL ], [ 0, %h_SWAP ], [ 0, %h_UNPACK_SEQUENCE_TWO_TUPLE ], [ 1, %h_UNPACK_SEQUENCE_TUPLE ], [ 0, %h_UNPACK_SEQUENCE_LIST ], [ 0, %h_TO_BOOL ], [ 0, %h_UNPACK_SEQUENCE ], [ 0, %h_TO_BOOL_ALWAYS_TRUE ], [ 0, %h_UNARY_NOT ], [ 0, %h_STORE_SUBSCR_LIST_INT ], [ 0, %h_STORE_SUBSCR_DICT ], [ 0, %h_TO_BOOL_STR ], [ 0, %h_TO_BOOL_NONE ], [ 0, %h_TO_BOOL_LIST ], [ 0, %h_TO_BOOL_INT ]
  %dest = getelementptr [4 x i8], ptr @targets, i32 %op
  indirectbr ptr %dest, [label %h_STORE_SUBSCR, label %h_TO_BOOL, label %h_UNARY_NOT, label %h_BINARY_OP, label %h_SWAP, label %h_UNPACK_SEQUENCE, label %h_STORE_SUBSCR_DICT, label %h_STORE_SUBSCR_LIST_INT, label %h_TO_BOOL_ALWAYS_TRUE, label %h_TO_BOOL_BOOL, label %h_TO_BOOL_INT, label %h_TO_BOOL_LIST, label %h_TO_BOOL_NONE, label %h_TO_BOOL_STR, label %h_UNPACK_SEQUENCE_LIST, label %h_UNPACK_SEQUENCE_TUPLE, label %h_UNPACK_SEQUENCE_TWO_TUPLE]

}
