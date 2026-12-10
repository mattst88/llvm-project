/// N32 runtimes in the old layout are named mipsn32{,el} so that they do not
/// collide with the N64 ones.

// RUN: %clang --target=mips64-linux-gnuabin32 -rtlib=compiler-rt \
// RUN:   -print-libgcc-file-name -resource-dir=%S/Inputs/resource_dir_mips_n32 \
// RUN:   | FileCheck --check-prefix=N32 %s
// RUN: %clang --target=mips64-linux-gnuabi64 -mabi=n32 -rtlib=compiler-rt \
// RUN:   -print-libgcc-file-name -resource-dir=%S/Inputs/resource_dir_mips_n32 \
// RUN:   | FileCheck --check-prefix=N32 %s
// RUN: %clang --target=mips64el-linux-gnuabin32 -rtlib=compiler-rt \
// RUN:   -print-libgcc-file-name -resource-dir=%S/Inputs/resource_dir_mips_n32 \
// RUN:   | FileCheck --check-prefix=N32EL %s
// RUN: %clang --target=mips64-linux-gnuabi64 -rtlib=compiler-rt \
// RUN:   -print-libgcc-file-name -resource-dir=%S/Inputs/resource_dir_mips_n32 \
// RUN:   | FileCheck --check-prefix=N64 %s
// RUN: %clang --target=mips64el-linux-gnuabin32 -mabi=64 -rtlib=compiler-rt \
// RUN:   -print-libgcc-file-name -resource-dir=%S/Inputs/resource_dir_mips_n32 \
// RUN:   | FileCheck --check-prefix=N64EL %s

// N32:   lib{{/|\\}}linux{{/|\\}}libclang_rt.builtins-mipsn32.a
// N32EL: lib{{/|\\}}linux{{/|\\}}libclang_rt.builtins-mipsn32el.a
// N64:   lib{{/|\\}}linux{{/|\\}}libclang_rt.builtins-mips64.a
// N64EL: lib{{/|\\}}linux{{/|\\}}libclang_rt.builtins-mips64el.a
