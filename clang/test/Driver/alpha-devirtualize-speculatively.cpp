// C++ code targeting Alpha devirtualizes virtual calls speculatively by
// default when optimizing.

// RUN: %clang -### -c -O2 --target=alpha-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ON
// RUN: %clang -### -c -O2 --target=alpha-unknown-linux-gnu \
// RUN:   -fno-devirtualize-speculatively %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c -O2 --target=alpha-unknown-linux-gnu -x c %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c -O2 --target=x86_64-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c -O2 --target=x86_64-unknown-linux-gnu \
// RUN:   -fdevirtualize-speculatively %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=ON

// Without optimization nothing removes the type tests.
// RUN: %clang -### -c --target=alpha-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c -O0 --target=alpha-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF
// RUN: %clang -### -c -O2 -O0 --target=alpha-unknown-linux-gnu %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=OFF

// ON: "-fdevirtualize-speculatively"
// OFF-NOT: "-fdevirtualize-speculatively"
