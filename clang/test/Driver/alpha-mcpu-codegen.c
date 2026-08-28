// REQUIRES: alpha-registered-target

// The back end knows GCC's part-number spellings of the processors: none of
// them draws "not a recognized processor", which only code generation reports.
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21064 -c -o /dev/null %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=QUIET --allow-empty
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21164 -c -o /dev/null %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=QUIET --allow-empty
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21164a -c -o /dev/null %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=QUIET --allow-empty
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21164pc -c -o /dev/null %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=QUIET --allow-empty
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21164PC -c -o /dev/null %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=QUIET --allow-empty
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21264a -c -o /dev/null %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=QUIET --allow-empty
// QUIET-NOT: error:
// QUIET-NOT: warning:

// The part numbers carry their EV twin's extensions: 21164a is ev56 (BWX) and
// 21064 is ev4 (none), so only the first can use stb.
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21164a -O2 -S -o - %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=BWX
// RUN: %clang --target=alpha-unknown-linux-gnu -mcpu=21064 -O2 -S -o - %s \
// RUN:   2>&1 | FileCheck %s --check-prefix=NOBWX
// BWX: stb
// NOBWX-NOT: stb
void store_byte(char *p, char v) { *p = v; }
