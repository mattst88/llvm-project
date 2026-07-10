// RUN: %clang_cc1 -triple alpha-unknown-linux-gnu -emit-llvm -o - %s | FileCheck %s

// CHECK-LABEL: define{{.*}} void @r65(ptr {{.*}}sret(i128) align 16 %{{.*}}, i65 noundef %x)
_BitInt(65) r65(_BitInt(65) x) { return x; }

// CHECK-LABEL: define{{.*}} void @r128(ptr {{.*}}sret(i128) align 16 %{{.*}}, i128 noundef %x)
unsigned _BitInt(128) r128(unsigned _BitInt(128) x) { return x; }

// CHECK-LABEL: define{{.*}} void @r129(ptr {{.*}}sret(i256) align 16 %{{.*}}, ptr noundef byval(i256) align 16 %0)
_BitInt(129) r129(_BitInt(129) x) { return x; }

// CHECK-LABEL: define{{.*}} i64 @r64(i64 noundef %x)
_BitInt(64) r64(_BitInt(64) x) { return x; }

// CHECK-LABEL: define{{.*}} void @i128(ptr {{.*}}sret(i128) align 16 %{{.*}}, i128 noundef %x)
__int128 i128(__int128 x) { return x; }
