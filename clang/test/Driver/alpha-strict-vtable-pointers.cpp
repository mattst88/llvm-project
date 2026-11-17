// C++ code targeting Alpha assumes by default that vtable pointers do not
// change, so virtual calls on an object of known type become direct calls.

// RUN: %clang -### -c --target=alpha-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ON
// RUN: %clang -### -c --target=alpha-unknown-linux-gnu \
// RUN:   -fno-strict-vtable-pointers %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c --target=alpha-unknown-linux-gnu -x c %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c --target=x86_64-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c --target=x86_64-unknown-linux-gnu \
// RUN:   -fstrict-vtable-pointers %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ON

// ON: "-fstrict-vtable-pointers"
// OFF-NOT: "-fstrict-vtable-pointers"
