//=- PARISCCombine.td - Define PARISC Combine Rules ----------*- tablegen -*-=//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

include "llvm/Target/GlobalISel/Combine.td"

// A word's signed division or remainder by a constant is a multiply by its
// reciprocal, as a udiv's already is.
def parisc_sdiv_by_const : GICombineRule<
  (defs root:$root),
  (match (wip_match_opcode G_SDIV, G_SREM):$root,
   [{ return matchWordSDivOrSRemByConst(*${root}, MRI); }]),
  (apply [{ Helper.applySDivOrSRemByConst(*${root}); }])>;

def PARISCPreLegalizerCombiner: GICombiner<
  "PARISCPreLegalizerCombinerImpl",
  [all_combines, memcpy_family_combines, parisc_sdiv_by_const]> {
}

// Post-legalization combines must preserve legality.
def PARISCPostLegalizerCombiner
    : GICombiner<"PARISCPostLegalizerCombinerImpl",
                 [sub_to_add, combines_for_extload, redundant_and,
                  identity_combines, shift_immed_chain,
                  commute_constant_to_rhs, simplify_neg_minmax,
                  simplify_add_to_sub,
                  funnel_shift_from_or_shift_constants_are_legal]> {
}
