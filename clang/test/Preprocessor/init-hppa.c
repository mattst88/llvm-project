// RUN: %clang_cc1 -E -dM -ffreestanding -triple=hppa-unknown-linux-gnu < /dev/null \
// RUN:   | FileCheck -match-full-lines -check-prefix HPPA %s
//
// HPPA-DAG: #define _HPPA_1_1 1
// HPPA-DAG: #define _PA_RISC_ 1
// HPPA-DAG: #define __PA_RISC__ 1
// HPPA-DAG: #define __BIG_ENDIAN__ 1
// HPPA-DAG: #define __BYTE_ORDER__ __ORDER_BIG_ENDIAN__
// HPPA-DAG: #define __INT_MAX__ 2147483647
// HPPA-DAG: #define __LONG_MAX__ 2147483647L
// HPPA-DAG: #define __POINTER_WIDTH__ 32
// HPPA-DAG: #define __SIZEOF_LONG__ 4
// HPPA-DAG: #define __SIZEOF_POINTER__ 4
// HPPA-DAG: #define __hppa 1
// HPPA-DAG: #define __hppa__ 1
// HPPA-DAG: #define __hppa1_1__ 1
// HPPA-DAG: #define __linux__ 1
// long double is double, and nothing is aligned beyond 8 bytes.
// HPPA-DAG: #define __BIGGEST_ALIGNMENT__ 8
// HPPA-DAG: #define __LDBL_MANT_DIG__ 53
// HPPA-DAG: #define __SIZEOF_LONG_DOUBLE__ 8
// Atomics up to a doubleword are lock-free, as in gcc: libgcc's __sync
// routines, which go through the kernel's light-weight syscall.
// HPPA-DAG: #define __CLANG_ATOMIC_CHAR_LOCK_FREE 2
// HPPA-DAG: #define __CLANG_ATOMIC_SHORT_LOCK_FREE 2
// HPPA-DAG: #define __CLANG_ATOMIC_INT_LOCK_FREE 2
// HPPA-DAG: #define __CLANG_ATOMIC_LONG_LOCK_FREE 2
// HPPA-DAG: #define __CLANG_ATOMIC_LLONG_LOCK_FREE 2
// HPPA-DAG: #define __CLANG_ATOMIC_POINTER_LOCK_FREE 2
// HPPA-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_1 1
// HPPA-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_2 1
// HPPA-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_4 1
// HPPA-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_8 1

// RUN: %clang_cc1 -E -dM -ffreestanding -triple=hppa64-unknown-linux-gnu < /dev/null \
// RUN:   | FileCheck -match-full-lines -check-prefix HPPA64 %s
//
// HPPA64-DAG: #define _LP64 1
// HPPA64-DAG: #define _PA_RISC2_0 1
// HPPA64-DAG: #define __BIG_ENDIAN__ 1
// HPPA64-DAG: #define __LONG_MAX__ 9223372036854775807L
// HPPA64-DAG: #define __LP64__ 1
// HPPA64-DAG: #define __PA_RISC2_0__ 1
// HPPA64-DAG: #define __POINTER_WIDTH__ 64
// HPPA64-DAG: #define __SIZEOF_LONG__ 8
// HPPA64-DAG: #define __SIZEOF_POINTER__ 8
// HPPA64-DAG: #define __hppa 1
// HPPA64-DAG: #define __hppa64__ 1
// HPPA64-DAG: #define __hppa__ 1
// long double is the IEEE quad, and alignment goes to 16 bytes, as in gcc.
// HPPA64-DAG: #define __BIGGEST_ALIGNMENT__ 16
// HPPA64-DAG: #define __LDBL_MANT_DIG__ 113
// HPPA64-DAG: #define __LDBL_MAX_EXP__ 16384
// HPPA64-DAG: #define __SIZEOF_LONG_DOUBLE__ 16
// Atomics up to a doubleword are lock-free, as in gcc: libgcc's __sync
// routines, which go through the kernel's light-weight syscall.
// HPPA64-DAG: #define __CLANG_ATOMIC_CHAR_LOCK_FREE 2
// HPPA64-DAG: #define __CLANG_ATOMIC_SHORT_LOCK_FREE 2
// HPPA64-DAG: #define __CLANG_ATOMIC_INT_LOCK_FREE 2
// HPPA64-DAG: #define __CLANG_ATOMIC_LONG_LOCK_FREE 2
// HPPA64-DAG: #define __CLANG_ATOMIC_LLONG_LOCK_FREE 2
// HPPA64-DAG: #define __CLANG_ATOMIC_POINTER_LOCK_FREE 2
// HPPA64-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_1 1
// HPPA64-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_2 1
// HPPA64-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_4 1
// HPPA64-DAG: #define __GCC_HAVE_SYNC_COMPARE_AND_SWAP_8 1

// RUN: %clang_cc1 -E -dM -ffreestanding -triple=hppa-unknown-linux-gnu \
// RUN:   -target-feature +soft-float < /dev/null \
// RUN:   | FileCheck -match-full-lines -check-prefix SOFT %s
// RUN: %clang_cc1 -E -dM -ffreestanding -triple=hppa64-unknown-linux-gnu \
// RUN:   -target-feature +soft-float < /dev/null \
// RUN:   | FileCheck -match-full-lines -check-prefix SOFT %s
// SOFT: #define __SOFTFP__ 1
//
// RUN: %clang_cc1 -E -dM -ffreestanding -triple=hppa-unknown-linux-gnu < /dev/null \
// RUN:   | FileCheck -check-prefix HARD %s
// HARD-NOT: __SOFTFP__
