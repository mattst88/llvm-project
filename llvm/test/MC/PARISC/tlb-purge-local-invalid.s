# RUN: not llvm-mc -triple=hppa-unknown-linux-gnu %s 2>&1 | FileCheck %s

# PA2.0's ",l" purges this processor's own translation, and only pdtlb and
# pitlb take it; GNU as refuses it on the entry purges.

# CHECK: [[@LINE+1]]:1: error: the entry purges take no ,l
pdtlbe,l %r1(%sr1,%r2)
# CHECK: [[@LINE+1]]:1: error: the entry purges take no ,l
pitlbe,l,m %r1(%sr1,%r2)
# CHECK-NOT: error
pdtlb,l %r1(%sr1,%r2)
pitlb,l,m %r1(%sr1,%r2)
