# RUN: llvm-mc -triple=alpha-unknown-linux-gnu -show-encoding %s | FileCheck %s

## `.set move' is a mode of the assembler, which is ignored, but `.set move, 5'
## assigns to a symbol of that name.
	.set	noat
	.set	move
	.set	move, 5
	lda	$1, move($31)
# CHECK: move = 5
# CHECK: lda $1, {{move|5}}($31)
.if move != 5
.error "move was not assigned"
.endif
