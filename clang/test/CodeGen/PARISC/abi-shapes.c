// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefix=NARROW
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefix=WIDE

// How each aggregate and _Complex shape is passed, after an int, and returned.
// gcc is the oracle: E/abi runs these shapes under qemu-hppa against gcc on
// narrow, and gcc's code for these same functions on wide takes and returns
// them in the same registers.
//
// Narrow, an aggregate of up to 8 bytes goes in registers and a larger one by
// reference and through a hidden pointer; _Complex float fits in two words and
// _Complex double does not.  Wide, an aggregate or _Complex of up to 16 bytes
// goes in registers; a larger one is passed in registers too but returned
// through a hidden pointer.  long double is double narrow and quad wide.

typedef struct { char a; } S1;
typedef struct { char a, b; } S2;
typedef struct { char c[3]; } S3;
typedef struct { short a, b; } S4;
typedef struct { char c[5]; } S5;
typedef struct { short a, b, c; } S6;
typedef struct { char c[7]; } S7;
typedef struct { char c[9]; } S9;
typedef struct { int a, b, c; } S12;
typedef struct { long long a, b; } S16;
typedef struct { float f; } SF1;
typedef struct { double d; } SD1;
typedef struct { float a, b; } SFF;
typedef struct { double a, b; } SDD;
typedef struct { long double x; } SLD;
typedef struct { float _Complex c; } SCF;
typedef struct { unsigned a : 3; int b : 13; long long c : 40; } SB;
typedef struct __attribute__((aligned(16))) { long a, b; } SA16;
typedef union { long long l; int i[2]; char c[8]; } U8;
typedef union { double d; long long l; } UFD;
typedef union { float f; int i; } UFI;

// NARROW-LABEL: define{{.*}} i8 @a_s1(
// NARROW-SAME: i32 noundef %i, i8 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_s1(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
S1 a_s1(int i, S1 x) { return x; }

// NARROW-LABEL: define{{.*}} i16 @a_s2(
// NARROW-SAME: i32 noundef %i, i16 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_s2(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
S2 a_s2(int i, S2 x) { return x; }

// NARROW-LABEL: define{{.*}} i24 @a_s3(
// NARROW-SAME: i32 noundef %i, i24 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_s3(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
S3 a_s3(int i, S3 x) { return x; }

// NARROW-LABEL: define{{.*}} i32 @a_s4(
// NARROW-SAME: i32 noundef %i, i32 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_s4(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
S4 a_s4(int i, S4 x) { return x; }

// NARROW-LABEL: define{{.*}} i40 @a_s5(
// NARROW-SAME: i32 noundef %i, i40 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_s5(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
S5 a_s5(int i, S5 x) { return x; }

// NARROW-LABEL: define{{.*}} i48 @a_s6(
// NARROW-SAME: i32 noundef %i, i48 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_s6(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
S6 a_s6(int i, S6 x) { return x; }

// NARROW-LABEL: define{{.*}} i56 @a_s7(
// NARROW-SAME: i32 noundef %i, i56 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_s7(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
S7 a_s7(int i, S7 x) { return x; }

// NARROW-LABEL: define{{.*}} void @a_s9(
// NARROW-SAME: ptr {{.*}}sret(%struct.S9) align 1
// NARROW-SAME: {{.*}}%agg.result, i32 noundef %i,
// NARROW-SAME: ptr {{.*}}dereferenceable(9) %x)
// WIDE-LABEL: define{{.*}} [2 x i64] @a_s9(
// WIDE-SAME: i32 noundef %i, [2 x i64] %x.coerce)
S9 a_s9(int i, S9 x) { return x; }

// NARROW-LABEL: define{{.*}} void @a_s12(
// NARROW-SAME: ptr {{.*}}sret(%struct.S12) align 4
// NARROW-SAME: {{.*}}%agg.result, i32 noundef %i,
// NARROW-SAME: ptr {{.*}}dereferenceable(12) %x)
// WIDE-LABEL: define{{.*}} [2 x i64] @a_s12(
// WIDE-SAME: i32 noundef %i, [2 x i64] %x.coerce)
S12 a_s12(int i, S12 x) { return x; }

// NARROW-LABEL: define{{.*}} void @a_s16(
// NARROW-SAME: ptr {{.*}}sret(%struct.S16) align 8
// NARROW-SAME: {{.*}}%agg.result, i32 noundef %i,
// NARROW-SAME: ptr {{.*}}dereferenceable(16) %x)
// WIDE-LABEL: define{{.*}} [2 x i64] @a_s16(
// WIDE-SAME: i32 noundef %i, [2 x i64] %x.coerce)
S16 a_s16(int i, S16 x) { return x; }

// NARROW-LABEL: define{{.*}} i32 @a_sf1(
// NARROW-SAME: i32 noundef %i, i32 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_sf1(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
SF1 a_sf1(int i, SF1 x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_sd1(
// NARROW-SAME: i32 noundef %i, i64 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_sd1(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
SD1 a_sd1(int i, SD1 x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_sff(
// NARROW-SAME: i32 noundef %i, i64 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_sff(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
SFF a_sff(int i, SFF x) { return x; }

// NARROW-LABEL: define{{.*}} void @a_sdd(
// NARROW-SAME: ptr {{.*}}sret(%struct.SDD) align 8
// NARROW-SAME: {{.*}}%agg.result, i32 noundef %i,
// NARROW-SAME: ptr {{.*}}dereferenceable(16) %x)
// WIDE-LABEL: define{{.*}} [2 x i64] @a_sdd(
// WIDE-SAME: i32 noundef %i, [2 x i64] %x.coerce)
SDD a_sdd(int i, SDD x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_sld(
// NARROW-SAME: i32 noundef %i, i64 %x.coerce)
// WIDE-LABEL: define{{.*}} [2 x i64] @a_sld(
// WIDE-SAME: i32 noundef %i, [2 x i64] %x.coerce)
SLD a_sld(int i, SLD x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_scf(
// NARROW-SAME: i32 noundef %i, i64 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_scf(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
SCF a_scf(int i, SCF x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_sb(
// NARROW-SAME: i32 noundef %i, i64 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_sb(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
SB a_sb(int i, SB x) { return x; }

// NARROW-LABEL: define{{.*}} void @a_sa16(
// NARROW-SAME: ptr {{.*}}sret(%struct.SA16) align 16
// NARROW-SAME: {{.*}}%agg.result, i32 noundef %i,
// NARROW-SAME: ptr {{.*}}dereferenceable(16) %x)
// WIDE-LABEL: define{{.*}} [2 x i64] @a_sa16(
// WIDE-SAME: i32 noundef %i, [2 x i64] %x.coerce)
SA16 a_sa16(int i, SA16 x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_u8(
// NARROW-SAME: i32 noundef %i, i64 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_u8(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
U8 a_u8(int i, U8 x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_ufd(
// NARROW-SAME: i32 noundef %i, i64 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_ufd(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
UFD a_ufd(int i, UFD x) { return x; }

// NARROW-LABEL: define{{.*}} i32 @a_ufi(
// NARROW-SAME: i32 noundef %i, i32 %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_ufi(
// WIDE-SAME: i32 noundef %i, i64 %x.coerce)
UFI a_ufi(int i, UFI x) { return x; }

// NARROW-LABEL: define{{.*}} i64 @a_cf(
// NARROW-SAME: i32 noundef %i, i64 noundef %x.coerce)
// WIDE-LABEL: define{{.*}} i64 @a_cf(
// WIDE-SAME: i32 noundef %i, i64 noundef %x.coerce)
float _Complex a_cf(int i, float _Complex x) { return x; }

// NARROW-LABEL: define{{.*}} void @a_cd(
// NARROW-SAME: ptr {{.*}}sret({ double, double }) align 8
// NARROW-SAME: {{.*}}%agg.result, i32 noundef %i,
// NARROW-SAME: ptr {{.*}}dereferenceable(16) %x)
// WIDE-LABEL: define{{.*}} [2 x i64] @a_cd(
// WIDE-SAME: i32 noundef %i, [2 x i64] noundef %x.coerce)
double _Complex a_cd(int i, double _Complex x) { return x; }

// NARROW-LABEL: define{{.*}} void @a_cld(
// NARROW-SAME: ptr {{.*}}sret({ double, double }) align 8
// NARROW-SAME: {{.*}}%agg.result, i32 noundef %i,
// NARROW-SAME: ptr {{.*}}dereferenceable(16) %x)
// WIDE-LABEL: define{{.*}} void @a_cld(
// WIDE-SAME: ptr {{.*}}sret({ fp128, fp128 }) align 16
// WIDE-SAME: {{.*}}%agg.result, i32 noundef %i,
// WIDE-SAME: [4 x i64] noundef %x.coerce)
long double _Complex a_cld(int i, long double _Complex x) { return x; }
