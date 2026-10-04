// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -fsyntax-only -verify %s
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -fsyntax-only -verify \
// RUN:   -DWIDE %s
// expected-no-diagnostics

// An atomic object is aligned as the integer of its size, as in gcc, so an
// _Atomic struct gcc lays out is one clang lays out the same way, and every
// one up to a doubleword is always lock-free.

struct s2 { char a[2]; };
struct s4 { char a[4]; };
struct s8 { char a[8]; };
struct s16 { char a[16]; };

_Static_assert(_Alignof(_Atomic struct s2) == 2, "");
_Static_assert(_Alignof(_Atomic struct s4) == 4, "");
_Static_assert(_Alignof(_Atomic struct s8) == 8, "");
_Static_assert(_Alignof(_Atomic long long) == 8, "");
_Static_assert(_Alignof(_Atomic double) == 8, "");

_Static_assert(__atomic_always_lock_free(1, 0), "");
_Static_assert(__atomic_always_lock_free(2, 0), "");
_Static_assert(__atomic_always_lock_free(4, 0), "");
_Static_assert(__atomic_always_lock_free(8, 0), "");
_Static_assert(!__atomic_always_lock_free(16, 0), "");

// Wide has a 16-byte integer, but no atomic operation on one.  Narrow, gcc
// aligns a 16-byte struct to 8 and clang leaves it at 1.
#ifdef WIDE
_Static_assert(_Alignof(_Atomic struct s16) == 16, "");
#else
_Static_assert(_Alignof(_Atomic struct s16) == 1, "");
#endif
