//===-- PARISCMulSynthesis.cpp - Multiply by a constant as shifts ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISCMulSynthesis.h"
#include "llvm/Support/MathExtras.h"
#include <algorithm>

using namespace llvm;

static constexpr unsigned NoChain = ~0u;

// Past this many searches a constant keeps the best chain found so far.  A
// word's deeper search costs little; a doubleword's, for a huge constant,
// often spends it all and finds nothing, so it gets less.
static unsigned maxSearches(unsigned Bits) { return Bits <= 32 ? 8000 : 2000; }

// The instructions a step adds to its child's: shladd shifts by 1, 2 or 3 and
// adds in one, and anything else needs the shift on its own.
static unsigned stepCost(PARISCMulSynthesis::Kind K, unsigned Sh) {
  switch (K) {
  case PARISCMulSynthesis::Leaf:
    return 0;
  case PARISCMulSynthesis::Shl:
    return 1;
  case PARISCMulSynthesis::ShlAddT:
  case PARISCMulSynthesis::ShlAddX:
    return Sh <= 3 ? 1 : 2;
  case PARISCMulSynthesis::ShlSubT:
  case PARISCMulSynthesis::ShlSubX:
  case PARISCMulSynthesis::XShlSubT:
  case PARISCMulSynthesis::ShlAddXK:
    return 2;
  }
  llvm_unreachable("unknown step");
}

// A factor of 2^Sh + 1 or 2^Sh - 1, or one more or less than a multiple of a
// power of two, of an odd N; shladd's cheaper forms first, to prune the rest.
void PARISCMulSynthesis::tryOddSteps(
    uint64_t N, bool OnlySubs,
    function_ref<void(Kind, unsigned, uint64_t)> Try) const {
  if (!OnlySubs) {
    unsigned AddSh = llvm::countr_zero(N - 1);
    for (unsigned Sh = 1; Sh <= 3; ++Sh)
      if (N % ((uint64_t(1) << Sh) + 1) == 0)
        Try(ShlAddT, Sh, N / ((uint64_t(1) << Sh) + 1));
    Try(ShlAddX, AddSh, (N - 1) >> AddSh);
  }
  for (unsigned Sh = 2, E = std::min<unsigned>(llvm::bit_width(N), Bits - 1);
       Sh <= E; ++Sh) {
    uint64_t Plus = (uint64_t(1) << Sh) + 1;
    if (!OnlySubs && Sh > 3 && Plus <= N && N % Plus == 0)
      Try(ShlAddT, Sh, N / Plus);
    uint64_t Minus = (uint64_t(1) << Sh) - 1;
    if (Minus <= N && N % Minus == 0)
      Try(ShlSubT, Sh, N / Minus);
  }
  if (N + 1 != 0) {
    unsigned Sh = llvm::countr_zero(N + 1);
    if (Sh < Bits)
      Try(ShlSubX, Sh, (N + 1) >> Sh);
  }
  // Less than the next power of two.
  unsigned Sh = llvm::bit_width(N);
  if (Sh < Bits)
    Try(XShlSubT, Sh, (uint64_t(1) << Sh) - N);
}

// The cost of N * x if it is less than Limit, searched depth first and pruned
// by the best chain so far, as gcc's synth_mult does.  Every chain for an odd
// N ends in one of the steps tried below, each of whose children is smaller
// than N, so the recursion ends.
unsigned PARISCMulSynthesis::solve(uint64_t N, unsigned Limit) {
  if (Limit == 0)
    return NoChain;
  auto It = Memo.find(N);
  if (It != Memo.end())
    return It->second.Cost < Limit ? It->second.Cost : NoChain;
  auto Bound = NoChainBelow.find(N);
  if (Bound != NoChainBelow.end() && Bound->second >= Limit)
    return NoChain;
  if (++Searches > maxSearches(Bits))
    return NoChain;

  Step Best = {Limit, Leaf, 0, 0};
  bool Found = false;
  // A child only shifted need only be right modulo 2^(Bits - Sh), where its
  // negation may be smaller: 2^30 - 35 is -35 there, x - (9x << 2).  Every
  // step's smaller negation goes first, as a huge child's search can spend
  // the budget and find nothing.
  bool Late = false;
  auto Try = [&](Kind K, unsigned Sh, uint64_t Child) {
    unsigned SC = stepCost(K, Sh);
    if (SC >= Best.Cost)
      return;
    uint64_t NegChild = ((0 - (Child << Sh)) & mask()) >> Sh;
    bool HasNeg = (K == Shl || K == ShlAddX || K == ShlSubX || K == ShlAddXK) &&
                  NegChild != 0 && NegChild < Child;
    if (Late && !HasNeg)
      return;
    if (HasNeg && !Late) {
      unsigned C = solve(NegChild, Best.Cost - SC);
      if (C != NoChain)
        C = negatable(NegChild, C);
      if (C != NoChain) {
        Best = {C + SC, K, uint8_t(Sh), NegChild, /*NegChild=*/true};
        Found = true;
      }
      return;
    }
    unsigned C = solve(Child, Best.Cost - SC);
    if (C != NoChain) {
      Best = {C + SC, K, uint8_t(Sh), Child};
      Found = true;
    }
  };
  auto TrySteps = [&] {
    if (!(N & 1)) {
      unsigned Sh = llvm::countr_zero(N);
      Try(Shl, Sh, N >> Sh);
      // A shladd adds the shifted x in, as the combiner's
      // (2^Sh + 1) * 2^K is (x << (Sh + K)) + (x << K).
      uint64_t XK = uint64_t(1) << Sh;
      if (Sh <= 3 && N != XK) {
        unsigned AddSh = llvm::countr_zero(N - XK);
        Try(ShlAddXK, AddSh, (N - XK) >> AddSh);
      }
    } else {
      tryOddSteps(N, /*OnlySubs=*/false, Try);
    }
  };

  if (N == 1) {
    Best = {0, Leaf, 0, 0};
    Found = true;
  } else {
    TrySteps();
    Late = true;
    TrySteps();
  }
  if (Found) {
    Memo[N] = Best;
    return Best.Cost;
  }
  unsigned &B = NoChainBelow[N];
  B = std::max(B, Limit);
  return NoChain;
}

unsigned PARISCMulSynthesis::searchCost(uint64_t C, uint64_t NegC) {
  // DenseMap reserves the top two keys.  Each sign has its own search budget:
  // a small negative constant is a huge positive one, whose search can spend
  // the whole budget and find nothing.
  auto Solve = [&](uint64_t N, unsigned Limit) {
    Searches = 0;
    return N == 0 || N >= ~uint64_t(0) - 1 ? NoChain : solve(N, Limit);
  };
  unsigned Pos = Solve(C, maxCost(Bits) + 1);
  unsigned Limit = std::min(Pos, maxCost(Bits) + 1);
  unsigned Neg = Solve(NegC, Limit);
  // Negating a subtraction swaps its operands; anything else takes a sub
  // from zero.
  bool SubFromZero = false;
  if (Neg != NoChain) {
    Searches = 0;
    unsigned Free = negatable(NegC, Neg);
    SubFromZero = Free == NoChain;
    Neg = SubFromZero ? Neg + 1 : Free;
  }
  // On a tie the sub from zero wins: an add taking the product, as a narrow
  // doubleword's high word does, folds it into a subtraction.
  if (Neg < Limit || (SubFromZero && Neg == Pos)) {
    Root = NegC;
    Negated = true;
    return Neg;
  }
  Root = C;
  Negated = false;
  return Pos;
}

// The search spends its budget on the first factors it tries: a sparse
// doubleword constant's may find nothing, or a long chain, where adding or
// subtracting x at each run of ones is short (the FNV prime 2^40 + 435 is ten
// instructions through factors of 5 and seven this way, as gcc).  Either
// sign's such chain replaces the search's only if cheaper, as a tighter
// search limit can miss a chain a looser one finds.
unsigned PARISCMulSynthesis::cost(uint64_t C) {
  C &= mask();
  uint64_t NegC = (0 - C) & mask();
  unsigned Found = searchCost(C, NegC);
  unsigned Limit = std::min(Found, maxCost(Bits) + 1);
  DenseMap<uint64_t, Step> Chains;
  // DenseMap reserves the top two keys.
  auto Valid = [](uint64_t N) { return N != 0 && N < ~uint64_t(0) - 1; };
  unsigned Pos = Valid(C) ? onlyX(C, Chains) : NoChain;
  // The chain's negation is free if it ends in a subtraction.
  unsigned Neg = NoChain;
  if (Valid(NegC)) {
    uint64_t Odd = NegC >> llvm::countr_zero(NegC);
    Neg = onlyX(NegC, Chains);
    if (Odd == 1 || Chains[Odd].K != ShlSubX)
      ++Neg;
  }
  if (std::min(Pos, Neg) >= Limit)
    return Found;
  Negated = Neg < Pos;
  Root = Negated ? NegC : C;
  for (uint64_t N = Root;; N = Memo[N].Child) {
    Memo[N] = Chains[N];
    if (N == 1)
      break;
  }
  return std::min(Pos, Neg);
}

// The cheapest chain for N whose every step shifts and adds or subtracts x,
// its steps going into Chains: an odd N is its next lower or higher value
// with trailing zeros, one more or less than those shifted, so the chains
// reach only about two values a bit.  A subtraction wins a tie, as its
// negation is free.
unsigned PARISCMulSynthesis::onlyX(uint64_t N,
                                   DenseMap<uint64_t, Step> &Chains) {
  auto It = Chains.find(N);
  if (It != Chains.end())
    return It->second.Cost;
  Step Best = {0, Leaf, 0, 0};
  auto Try = [&](Kind K, unsigned Sh, uint64_t Child) {
    unsigned C = onlyX(Child, Chains) + stepCost(K, Sh);
    if (Best.K == Leaf || C <= Best.Cost)
      Best = {C, K, uint8_t(Sh), Child};
  };
  if (!(N & 1)) {
    unsigned Sh = llvm::countr_zero(N);
    Try(Shl, Sh, N >> Sh);
  } else if (N != 1) {
    unsigned Sh = llvm::countr_zero(N - 1);
    Try(ShlAddX, Sh, (N - 1) >> Sh);
    uint64_t Up = (N + 1) & mask();
    Sh = Up ? llvm::countr_zero(Up) : Bits;
    if (Sh < Bits)
      Try(ShlSubX, Sh, Up >> Sh);
  }
  Chains[N] = Best;
  return Best.Cost;
}

// A chain for N, whose chain costs Cost, costing no more than that and whose
// negation is free, or NoChain: a subtraction, shifted, of equal cost may
// have lost to an add found first.
unsigned PARISCMulSynthesis::negatable(uint64_t N, unsigned Cost) {
  if (subBelowShifts(N))
    return Cost;
  unsigned Sh = llvm::countr_zero(N);
  uint64_t Odd = N >> Sh;
  unsigned ShCost = Sh ? 1 : 0;
  Step Best = {Cost + 1 - ShCost, Leaf, 0, 0};
  if (Odd != 1)
    tryOddSteps(Odd, /*OnlySubs=*/true,
                [&](Kind K, unsigned SubSh, uint64_t Child) {
                  unsigned SC = stepCost(K, SubSh);
                  if (SC >= Best.Cost)
                    return;
                  unsigned C = solve(Child, Best.Cost - SC);
                  if (C != NoChain)
                    Best = {C + SC, K, uint8_t(SubSh), Child};
                });
  if (Best.K == Leaf)
    return NoChain;
  // Best costs no more than Odd's chain, which it replaces, and N's shifts
  // Odd unless the search budget cut N's search short.
  Memo[Odd] = Best;
  if (Sh)
    Memo[N] = {ShCost + Best.Cost, Shl, uint8_t(Sh), Odd};
  return ShCost + Best.Cost;
}

bool PARISCMulSynthesis::subBelowShifts(uint64_t N) const {
  for (; step(N).K == Shl; N = step(N).Child)
    if (step(N).NegChild)
      return true;
  Kind K = step(N).K;
  return K == ShlSubT || K == ShlSubX || K == XShlSubT;
}

// A word's multiply is two stores, two FP loads, xmpyu, a store and a load,
// the loads waiting on the stores; gcc spends up to ten instructions instead.
unsigned PARISCMulSynthesis::maxCost(unsigned Bits) {
  return Bits <= 32 ? 10 : 20;
}

// A step on a pair is two shifts, an add and an addc, two cycles on a PA-8900,
// where the doubleword xmpyu sequence takes about 23.  Eleven steps still win,
// by 4.5 cycles, but cost 44 instructions.
unsigned PARISCMulSynthesis::maxPairCost() { return 10; }
