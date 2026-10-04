# RUN: llvm-mc -triple=hppa-unknown-linux-gnu -filetype=obj %s -o - \
# RUN:   | llvm-readelf -s - | FileCheck %s

# A symbol reached through a TLS relocation is STT_TLS even when it is only
# referenced, as GNU as makes it; a NOTYPE reference to a .tdata definition
# in a shared library is a link error ("mismatches non-TLS reference").

# CHECK-DAG: TLS     GLOBAL DEFAULT   UND gd
# CHECK-DAG: TLS     GLOBAL DEFAULT   UND ld
# CHECK-DAG: TLS     GLOBAL DEFAULT   UND ie
# CHECK-DAG: TLS     GLOBAL DEFAULT   UND le
# CHECK-DAG: NOTYPE  GLOBAL DEFAULT   UND data

	addil	LT'gd-$tls_gdidx$, %r19
	ldo	RT'gd-$tls_gdidx$(%r1), %r26
	addil	LT'ld-$tls_ldidx$, %r19
	ldo	RT'ld-$tls_ldidx$(%r1), %r26
	addil	LR'ld-$tls_dtpoff$, %r28
	ldo	RR'ld-$tls_dtpoff$(%r1), %r20
	addil	LT'ie-$tls_ieoff$, %r19
	ldw	RT'ie-$tls_ieoff$(%r1), %r22
	addil	LR'le-$tls_leoff$, %r23
	ldo	RR'le-$tls_leoff$(%r1), %r23
	addil	LT'data, %r19
	ldw	RT'data(%r1), %r20
