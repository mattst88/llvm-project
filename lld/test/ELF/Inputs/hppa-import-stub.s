  .text
  .globl callee
  .type callee,@function
callee:
  bv,n %r0(%r2)
  .size callee, .-callee
