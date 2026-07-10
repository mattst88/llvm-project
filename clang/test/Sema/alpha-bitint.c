// RUN: %clang_cc1 -triple alpha-unknown-linux-gnu -fsyntax-only -verify %s
// expected-no-diagnostics

_Static_assert(__BITINT_MAXWIDTH__ == 8388608, "");

unsigned _BitInt(64) ok(unsigned _BitInt(64) x) { return x + 1; }
_BitInt(17) narrow(_BitInt(17) x) { return x + 1; }
unsigned _BitInt(128) wide(unsigned _BitInt(128) x) { return x / 3; }
_BitInt(1000) wider(_BitInt(1000) x, _BitInt(1000) y) { return x % y; }

_Static_assert(_Alignof(unsigned _BitInt(128)) == _Alignof(__int128), "");
_Static_assert(sizeof(_BitInt(129)) == 32 && _Alignof(_BitInt(129)) == 16, "");
