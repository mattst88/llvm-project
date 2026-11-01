//===-- PARISCMulSynthesis.h - Multiply by a constant as shifts -*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// PA-RISC has no integer multiply: a word goes through memory to the FP unit's
// xmpyu, and a doubleword is that plus its cross products.  A multiply by a
// constant is cheaper as a chain of shladd (a shift by 1, 2 or 3 and an add in one instruction), add,
// sub and shift, as gcc's synth_mult builds it.  This finds a short chain; the
// DAG and GlobalISel each build it from the steps.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_PARISC_PARISCMULSYNTHESIS_H
#define LLVM_LIB_TARGET_PARISC_PARISCMULSYNTHESIS_H

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/bit.h"
#include <cstdint>

namespace llvm {

class PARISCMulSynthesis {
public:
  // One step makes N * x from T = Child * x, the original x being X.
  enum Kind : uint8_t {
    Leaf,     // N == 1: X.
    Shl,      // T << Sh.
    ShlAddT,  // (T << Sh) + T.
    ShlSubT,  // (T << Sh) - T.
    ShlAddX,  // (T << Sh) + X.
    ShlSubX,  // (T << Sh) - X.
    XShlSubT, // (X << Sh) - T.
    ShlAddXK, // (T << Sh) + (X << K), N having K <= 3 trailing zeros.
  };
  struct Step {
    unsigned Cost;
    Kind K;
    uint8_t Sh;
    uint64_t Child;
    // T is -Child * x: shifted by Sh, T need only be right modulo
    // 2^(Bits - Sh), where -Child is, and Child's chain ends in a subtraction
    // that swaps its operands.
    bool NegChild = false;
  };

  explicit PARISCMulSynthesis(unsigned Bits) : Bits(Bits) {}

  // The instructions multiplying by C, a Bits-wide constant, take, or ~0u
  // when no chain is at most maxCost(Bits).
  unsigned cost(uint64_t C);

  // The most instructions worth spending instead of a Bits-wide multiply.
  static unsigned maxCost(unsigned Bits);

  // The same for a doubleword in a register pair, in steps of the chain cost()
  // finds for 64 bits.
  static unsigned maxPairCost();

  // After cost(C), builds C * X from MkShl(T, Sh), MkAdd(A, B), MkSub(A, B) and
  // MkNeg(A).
  template <typename ValT>
  ValT build(ValT X, function_ref<ValT(ValT, unsigned)> MkShl,
             function_ref<ValT(ValT, ValT)> MkAdd,
             function_ref<ValT(ValT, ValT)> MkSub,
             function_ref<ValT(ValT)> MkNeg) const {
    ValT Prod =
        build(Root, X, Negated && subBelowShifts(Root), MkShl, MkAdd, MkSub);
    return Negated && !subBelowShifts(Root) ? MkNeg(Prod) : Prod;
  }

private:
  // The step making N * x, for Root and its children.
  const Step &step(uint64_t N) const { return Memo.find(N)->second; }

  // Builds N * X, or -N * X when Neg is set and the negation reaches a
  // subtraction through shifts, which swaps its operands.
  template <typename ValT>
  ValT build(uint64_t N, ValT X, bool Neg,
             function_ref<ValT(ValT, unsigned)> MkShl,
             function_ref<ValT(ValT, ValT)> MkAdd,
             function_ref<ValT(ValT, ValT)> MkSub) const {
    const Step &S = step(N);
    if (S.K == Leaf)
      return X;
    ValT T = build(S.Child, X, (Neg && S.K == Shl) != S.NegChild, MkShl, MkAdd,
                   MkSub);
    auto Sub = [&](ValT A, ValT B) { return Neg ? MkSub(B, A) : MkSub(A, B); };
    switch (S.K) {
    case Leaf:
      break;
    case Shl:
      return MkShl(T, S.Sh);
    case ShlAddT:
      return MkAdd(MkShl(T, S.Sh), T);
    case ShlSubT:
      return Sub(MkShl(T, S.Sh), T);
    case ShlAddX:
      return MkAdd(MkShl(T, S.Sh), X);
    case ShlSubX:
      return Sub(MkShl(T, S.Sh), X);
    case XShlSubT:
      return Sub(MkShl(X, S.Sh), T);
    case ShlAddXK:
      return MkAdd(MkShl(T, S.Sh), MkShl(X, llvm::countr_zero(N)));
    }
    return T;
  }

  // N * x's chain is a subtraction, perhaps shifted, or shifts a negated
  // child, so negating it costs nothing.
  bool subBelowShifts(uint64_t N) const;

  // The chosen chain's cost, as cost() returns it, for C or its negation
  // NegC, from the search alone.
  unsigned searchCost(uint64_t C, uint64_t NegC);
  unsigned onlyX(uint64_t N, DenseMap<uint64_t, Step> &Chains);
  unsigned negatable(uint64_t N, unsigned Cost);
  void tryOddSteps(uint64_t N, bool OnlySubs,
                   function_ref<void(Kind, unsigned, uint64_t)> Try) const;
  unsigned solve(uint64_t N, unsigned Limit);
  uint64_t mask() const {
    return Bits == 64 ? ~uint64_t(0) : (uint64_t(1) << Bits) - 1;
  }

  unsigned Bits;
  DenseMap<uint64_t, Step> Memo;
  // No chain for N costs less than its value.
  DenseMap<uint64_t, unsigned> NoChainBelow;
  unsigned Searches = 0;
  uint64_t Root = 0;
  bool Negated = false;
};

} // namespace llvm

#endif
