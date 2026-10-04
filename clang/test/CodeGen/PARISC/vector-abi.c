// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefix=NARROW
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -emit-llvm -o - %s \
// RUN:   | FileCheck %s --check-prefix=WIDE

// gcc passes and returns a vector exactly as an aggregate of its size, in the
// general registers whatever its elements: narrow, up to two words
// right-justified and anything larger by reference; wide, left-justified
// doublewords, a vector wider than one starting on an even slot.  Checked
// against hppa2.0-unknown-linux-gnu-gcc and hppa64-unknown-linux-gnu-gcc.

typedef char v2qi __attribute__((vector_size(2)));
typedef float v1sf __attribute__((vector_size(4)));
typedef float v2sf __attribute__((vector_size(8)));
typedef int v4si __attribute__((vector_size(16)));

// NARROW-LABEL: define{{.*}} i16 @f2qi(i16 noundef %a.coerce)
// WIDE-LABEL: define{{.*}} i64 @f2qi(i64 %a.coerce)
v2qi f2qi(v2qi a) { return a; }

// NARROW-LABEL: define{{.*}} i32 @f1sf(i32 noundef %a.coerce)
// WIDE-LABEL: define{{.*}} i64 @f1sf(i64 %a.coerce)
v1sf f1sf(v1sf a) { return a; }

// NARROW-LABEL: define{{.*}} i64 @f2sf(i64 noundef %a.coerce)
// WIDE-LABEL: define{{.*}} i64 @f2sf(i64 noundef %a.coerce)
v2sf f2sf(v2sf a) { return a; }

// NARROW-LABEL: define{{.*}} void @f4si(ptr {{.*}}sret(<4 x i32>) align 16 %agg.result, i32 noundef %x, ptr {{.*}}dereferenceable(16) %0)
// WIDE-LABEL: define{{.*}} [2 x i64] @f4si(i32 noundef %x, [2 x i64] noundef %a.coerce)
v4si f4si(int x, v4si a) { return a; }

// va_arg reads a vector as the call passed it.
// NARROW-LABEL: define{{.*}} void @va4si(
// NARROW: va_arg ptr %ap, ptr
// WIDE-LABEL: define{{.*}} [2 x i64] @va4si(
// WIDE: getelementptr inbounds i8, ptr %argp.cur, i32 15
// WIDE: call ptr @llvm.ptrmask.p0.i64(ptr %{{.*}}, i64 -16)
v4si va4si(int n, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, n);
  v4si v = __builtin_va_arg(ap, v4si);
  __builtin_va_end(ap);
  return v;
}

// NARROW-LABEL: define{{.*}} i64 @va2sf(
// NARROW: va_arg ptr %ap, i64
v2sf va2sf(int n, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, n);
  v2sf v = __builtin_va_arg(ap, v2sf);
  __builtin_va_end(ap);
  return v;
}
