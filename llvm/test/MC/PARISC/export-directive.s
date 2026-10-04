# RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o %t
# RUN: llvm-readelf -s %t | FileCheck %s

# .export makes a symbol global, and like GNU as's other PA-RISC directives it
# is spelled in either case.  HP style sources, palo's crt0.S for one, write
# ".EXPORT $START$,entry".

# CHECK-DAG: GLOBAL DEFAULT {{.*}} $START$
# CHECK-DAG: GLOBAL DEFAULT {{.*}} lower
# CHECK-DAG: LOCAL  DEFAULT {{.*}} unexported

	.text
	.EXPORT $START$,entry
	.export lower
$START$:
lower:
unexported:
	nop
