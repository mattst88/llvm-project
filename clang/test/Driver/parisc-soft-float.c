// Check the PA-RISC flags that keep the floating-point registers unused.

// -mdisable-fpregs is GCC's flag for code that must not touch the
// floating-point registers.  The Linux kernel and palo are built with it.
// RUN: %clang --target=hppa-unknown-linux-gnu -mdisable-fpregs -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=SOFT %s
// RUN: %clang --target=hppa64-unknown-linux-gnu -mdisable-fpregs -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=SOFT %s

// -msoft-float is the same option to GCC.
// RUN: %clang --target=hppa-unknown-linux-gnu -msoft-float -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=SOFT %s
// SOFT: "-target-feature" "+soft-float"

// The last flag wins.
// RUN: %clang --target=hppa-unknown-linux-gnu -mdisable-fpregs \
// RUN:   -mno-disable-fpregs -### -c %s 2>&1 | FileCheck -check-prefix=HARD %s
// RUN: %clang --target=hppa-unknown-linux-gnu -msoft-float -mhard-float \
// RUN:   -### -c %s 2>&1 | FileCheck -check-prefix=HARD %s
// RUN: %clang --target=hppa-unknown-linux-gnu -mno-disable-fpregs \
// RUN:   -msoft-float -### -c %s 2>&1 | FileCheck -check-prefix=SOFT %s
// HARD: "-target-feature" "-soft-float"

// Without a flag the feature is left alone.
// RUN: %clang --target=hppa-unknown-linux-gnu -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=DEFAULT %s
// DEFAULT-NOT: "{{[+-]}}soft-float"

// The flag belongs to this target only.
// RUN: not %clang --target=x86_64-unknown-linux-gnu -mdisable-fpregs -c %s \
// RUN:   2>&1 | FileCheck -check-prefix=OTHER %s
// OTHER: unsupported option '-mdisable-fpregs' for target
