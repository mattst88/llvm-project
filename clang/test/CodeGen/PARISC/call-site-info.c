// REQUIRES: parisc-registered-target
// RUN: %clang_cc1 -triple hppa-unknown-linux-gnu -O2 -emit-obj \
// RUN:   -debug-info-kind=standalone -dwarf-version=5 -o - %s \
// RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s
// RUN: %clang_cc1 -triple hppa64-unknown-linux-gnu -O2 -emit-obj \
// RUN:   -debug-info-kind=standalone -dwarf-version=5 -o - %s \
// RUN:   | llvm-dwarfdump --debug-info - | FileCheck %s

// An optimized build with debug info says what each argument register holds
// at a call, as gcc does.

void take(int);

// CHECK:      DW_TAG_call_site
// CHECK:      DW_TAG_call_site_parameter
// CHECK-NEXT:   DW_AT_location (DW_OP_reg26 R26)
// CHECK-NEXT:   DW_AT_call_value (DW_OP_lit5)
void f(void) { take(5); }
