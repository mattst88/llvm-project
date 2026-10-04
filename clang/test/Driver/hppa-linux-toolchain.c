// A Gentoo-style hppa install keeps gcc's files under hppa1.1-unknown-linux-gnu
// in lib.  The driver finds crtbegin/crtend and libgcc there and links with
// GNU ld's hppalinux emulation.

// RUN: %clang -### %s --target=hppa1.1-unknown-linux-gnu -fuse-ld=ld \
// RUN:   --sysroot=%S/Inputs/hppa_linux_tree -rtlib=platform --unwindlib=platform 2>&1 \
// RUN:   | FileCheck --check-prefix=HPPA %s
// RUN: %clang -### %s --target=hppa-unknown-linux-gnu -fuse-ld=ld \
// RUN:   --sysroot=%S/Inputs/hppa_linux_tree -rtlib=platform --unwindlib=platform 2>&1 \
// RUN:   | FileCheck --check-prefix=HPPA %s
// HPPA: "{{.*}}ld{{(.exe)?}}" "--sysroot=[[SYSROOT:[^"]+]]"
// HPPA-SAME: "-m" "hppalinux"
// HPPA-SAME: "-dynamic-linker" "/lib/ld.so.1"
// HPPA-SAME: "{{.*}}/usr/lib/gcc/hppa1.1-unknown-linux-gnu/16/crtbegin{{S?}}.o"
// HPPA-SAME: "-L[[SYSROOT]]/usr/lib/gcc/hppa1.1-unknown-linux-gnu/16"
// HPPA-SAME: "-lgcc"
// HPPA-SAME: "{{.*}}/usr/lib/gcc/hppa1.1-unknown-linux-gnu/16/crtend{{S?}}.o"
