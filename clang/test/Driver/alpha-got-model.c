// RUN: %clang -target alpha-linux-gnu -S -### %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=DEFAULT
// RUN: %clang -target alpha-linux-gnu -mlarge-got -S -### %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=LARGE
// RUN: %clang -target alpha-linux-gnu -mno-large-got -S -### %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=NOLARGE
// RUN: %clang -target alpha-linux-gnu -mno-large-got -mlarge-got -S -### %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=LARGE
// RUN: %clang -target alpha-linux-gnu -mlarge-got -mno-large-got -S -### %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=NOLARGE

// -mlarge-got keeps direct calls to local functions out of the GOT.  With
// neither flag the backend decides from the optimization level, so no feature
// is passed; an explicit flag must also clear the opposite feature.

// DEFAULT: "-cc1"
// DEFAULT-NOT: large-got
// LARGE: "+large-got"
// LARGE-SAME: "-no-large-got"
// NOLARGE: "-large-got"
// NOLARGE-SAME: "+no-large-got"
