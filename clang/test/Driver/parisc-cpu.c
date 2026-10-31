// Check the PA-RISC processor and architecture selection flags.

// -mcpu= is clang's spelling.
// RUN: %clang --target=hppa-unknown-linux-gnu -mcpu=pa8000 -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=CPU-PA8000 %s
// CPU-PA8000: "-target-cpu" "pa8000"

// -mschedule= is GCC's spelling of the same thing, and uses GCC's processor
// names.  The Linux kernel build passes flags in this form.
// RUN: %clang --target=hppa-unknown-linux-gnu -mschedule=7100LC -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=SCHED-7100LC %s
// SCHED-7100LC: "-target-cpu" "pa7100lc"

// RUN: %clang --target=hppa-unknown-linux-gnu -mschedule=8000 -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=SCHED-8000 %s
// SCHED-8000: "-target-cpu" "pa8000"

// Without either flag the 32-bit target is generic and the wide target, which
// only exists on PA-RISC 2.0 hardware, is a PA 8000.
// RUN: %clang --target=hppa-unknown-linux-gnu -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=DEFAULT-32 %s
// DEFAULT-32: "-target-cpu" "generic"

// RUN: %clang --target=hppa64-unknown-linux-gnu -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=DEFAULT-64 %s
// DEFAULT-64: "-target-cpu" "pa8000"

// -march= selects the architecture level independently of the processor.
// RUN: %clang --target=hppa-unknown-linux-gnu -march=2.0 -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=ARCH-20 %s
// ARCH-20: "-target-feature" "+pa20"

// RUN: %clang --target=hppa-unknown-linux-gnu -march=1.1 -### -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=ARCH-11 %s
// ARCH-11: "-target-feature" "-pa20"

// An unknown processor is rejected.
// RUN: not %clang --target=hppa-unknown-linux-gnu -mcpu=pa9000 -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=BAD-CPU %s
// BAD-CPU: unknown target CPU 'pa9000'

// The wide ABI requires PA-RISC 2.0, so a 1.x processor is not a valid choice
// for it.
// RUN: not %clang --target=hppa64-unknown-linux-gnu -mcpu=pa7100 -c %s 2>&1 \
// RUN:   | FileCheck -check-prefix=BAD-WIDE-CPU %s
// BAD-WIDE-CPU: unknown target CPU 'pa7100'

// As in gcc, -march=2.0 schedules for the PA-8000 line unless told otherwise.
// RUN: %clang -### -c --target=hppa-unknown-linux-gnu -march=2.0 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=MARCH20
// MARCH20: "-target-cpu" "pa8000"
// RUN: %clang -### -c --target=hppa-unknown-linux-gnu -march=2.0 -mschedule=7100 %s 2>&1 \
// RUN:   | FileCheck %s --check-prefix=MARCH20S
// MARCH20S: "-target-cpu" "pa7100"
