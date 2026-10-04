// RUN: not llvm-mc -triple=hppa-unknown-linux-gnu %s 2>&1 | FileCheck %s

// A double-precision or quad operation cannot name a single-precision half.
// CHECK: :[[@LINE+1]]:2: error: expected a double-precision FP register
	fadd,dbl %fr4L,%fr5,%fr6
// CHECK: :[[@LINE+1]]:2: error: expected a double-precision FP register
	fcnvff,sgl,dbl %fr4L,%fr5L
// CHECK: :[[@LINE+1]]:2: error: expected a double-precision FP register
	fcpy,dbl %r4,%fr5
// CHECK: :[[@LINE+1]]:2: error: expected 3 operands
	fadd,dbl %fr4,%fr5
// CHECK: :[[@LINE+1]]:2: error: expected a double-precision FP register
	fadd,quad %fr4L,%fr5,%fr6
// CHECK: :[[@LINE+1]]:2: error: expected a double-precision FP register
	fcmp,quad,= %fr4R,%fr5
// CHECK: :[[@LINE+1]]:2: error: unrecognized instruction: fcmp,quad,!!
	fcmp,quad,!! %fr4,%fr5
// CHECK: :[[@LINE+1]]:2: error: expected a double-precision FP register
	fcnvff,dbl,quad %fr4R,%fr5
// CHECK: :[[@LINE+1]]:2: error: unrecognized instruction: fcnvff,sgl,wrd
	fcnvff,sgl,wrd %fr4,%fr5
// ,t truncates to an integer; GNU as ORs it into a float result's sub-op.
// CHECK: :[[@LINE+1]]:2: error: unrecognized instruction: fcnv,t,sgl,dbl
	fcnv,t,sgl,dbl %fr4,%fr5
// CHECK: :[[@LINE+1]]:2: error: unrecognized instruction: fcnv,w,uw
	fcnv,w,uw %fr4,%fr5
// CHECK: :[[@LINE+1]]:2: error: expected a double-precision FP register
	fcnv,uw,dbl %fr4,%fr5R
// CHECK: :[[@LINE+1]]:2: error: unrecognized instruction: fcmp,dbl,!!
	fcmp,dbl,!! %fr4,%fr5
// CHECK: :[[@LINE+1]]:12: error: expected completer after ','
	fadd,dbl, %fr4,%fr5,%fr6
