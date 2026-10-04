// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s
// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s --check-prefix=NARROW

// The wide ABI returns every integer narrower than a doubleword extended to
// the whole of r28 by its signedness, int and unsigned included, and a gcc
// caller uses r28 without extending it again.  Checked against
// hppa64-unknown-linux-gnu-gcc, whose callees end in extrd,s / extrd,u.
// Arguments stay as they are: gcc callers extend them, but gcc callees extend
// them again, so nothing relies on it.

enum e { E0, E1 };

// CHECK: define dso_local signext i32 @ri(i32 noundef %a)
// NARROW: define dso_local i32 @ri(i32 noundef %a)
int ri(int a) { return a; }
// CHECK: define dso_local zeroext i32 @ru(i32 noundef %a)
// NARROW: define dso_local i32 @ru(i32 noundef %a)
unsigned ru(unsigned a) { return a; }
// CHECK: define dso_local signext i16 @rs(
short rs(short a) { return a; }
// CHECK: define dso_local zeroext i16 @rus(
unsigned short rus(unsigned short a) { return a; }
// CHECK: define dso_local signext i8 @rc(
signed char rc(signed char a) { return a; }
// CHECK: define dso_local zeroext i1 @rb(
_Bool rb(int a) { return a > 3; }
// CHECK: define dso_local zeroext i32 @re(
enum e re(enum e a) { return a; }
// CHECK: define dso_local i64 @rl(
long rl(long a) { return a; }

// A call keeps the attribute, so the caller's extension can be dropped.
int fi(void);
// CHECK: define dso_local i64 @ci(
// CHECK: call signext i32 @fi()
long ci(void) { return fi(); }
