// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// PA-RISC returns an aggregate of at most two words in r28/r29, right-justified
// as if it were a big-endian integer of the aggregate's own size.  Anything
// larger is written through a buffer whose address the caller passes in r28.

struct s1  { char a; };
struct s3  { char a[3]; };
struct s4  { int a; };
struct s5  { char a[5]; };
struct s8  { int a, b; };
struct s9  { int a, b; char c; };
struct s16 { int a, b, c, d; };

// CHECK-LABEL: define{{.*}} i8 @r1(
struct s1 r1(struct s1 x) { return x; }

// CHECK-LABEL: define{{.*}} i24 @r3(
struct s3 r3(struct s3 x) { return x; }

// CHECK-LABEL: define{{.*}} i32 @r4(
struct s4 r4(struct s4 x) { return x; }

// CHECK-LABEL: define{{.*}} i40 @r5(
struct s5 r5(struct s5 x) { return x; }

// CHECK-LABEL: define{{.*}} i64 @r8(
struct s8 r8(struct s8 x) { return x; }

// Over two words: indirect.
// CHECK-LABEL: define{{.*}} void @r9(ptr{{.*}} sret(%struct.s9)
struct s9 r9(struct s9 x) { return x; }

// CHECK-LABEL: define{{.*}} void @r16(ptr{{.*}} sret(%struct.s16)
struct s16 r16(struct s16 x) { return x; }

// _Complex follows the same size rule: two floats fit in the pair, two doubles
// do not.
// CHECK-LABEL: define{{.*}} i64 @rc(
float _Complex rc(float a, float b) { return a + b * 1.0if; }

// CHECK-LABEL: define{{.*}} void @rz(ptr{{.*}} sret({ double, double })
double _Complex rz(double a, double b) { return a + b * 1.0i; }

// Scalars are unaffected.
// CHECK-LABEL: define{{.*}} i32 @ri(
int ri(int x) { return x; }

// CHECK-LABEL: define{{.*}} double @rd(
double rd(double x) { return x; }

// Arguments follow the same rule: at most two words travel in registers, and
// anything larger is passed as a pointer to a copy the caller makes.  The
// callee owns that copy and may write to it, as GCC's callees do, so the
// pointer is a plain indirect argument, not byval.

// CHECK-LABEL: define{{.*}} void @a3(i24
void a3(struct s3 x) {}

// CHECK-LABEL: define{{.*}} void @a8(i64
void a8(struct s8 x) {}

// CHECK-LABEL: define{{.*}} void @a9(ptr {{.*}}dead_on_return dereferenceable(12) %x)
void a9(struct s9 x) {}

// CHECK-LABEL: define{{.*}} void @a16(ptr {{.*}}dead_on_return dereferenceable(16) %x)
void a16(struct s16 x) {}

// CHECK-LABEL: define{{.*}} void @ac(i64
void ac(float _Complex z) {}

// CHECK-LABEL: define{{.*}} void @az(ptr {{.*}}dead_on_return dereferenceable(16) %z)
void az(double _Complex z) {}

// The caller passes a temporary, never its own object.
struct s9 gs9;
// CHECK-LABEL: define{{.*}} void @pass9()
// CHECK:         %[[TMP:.*]] = alloca %struct.s9
// CHECK:         call void @llvm.memcpy{{.*}}(ptr {{.*}}%[[TMP]], ptr {{.*}}@gs9,
// CHECK:         call void @a9(ptr {{.*}}%[[TMP]])
void pass9(void) { a9(gs9); }
