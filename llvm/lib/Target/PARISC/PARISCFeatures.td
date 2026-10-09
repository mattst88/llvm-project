//===-- PARISCFeatures.td - PARISC Subtarget Features ------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// CPU Features
//===----------------------------------------------------------------------===//

def FeaturePA20 : SubtargetFeature<"pa20", "HasPA20", "true",
    "Enable PA 2.0 instruction set">;

// Matches gcc's -mlong-calls.  When set, direct calls use the absolute
// ldil/ldo/bve long-call sequence (reaches any target, but never routes
// through a linker/module-loader stub, so it does not switch %dp across a DSO
// boundary).  When clear (the default), direct calls use the PCREL22F b,l form,
// which the linker/module loader can redirect through a %dp-switching stub --
// required for loadable modules.  The Linux kernel builds vmlinux with
// -mlong-calls and modules without it.
def FeatureLongCalls : SubtargetFeature<"long-calls", "HasLongCalls", "true",
    "Use absolute long calls instead of PCREL22F b,l">;

// Matches gcc's -mdisable-fpregs and -msoft-float, which are one option.  No
// floating-point register is used for anything: floating-point values live in
// general registers and are passed there like integers of their size,
// floating-point arithmetic is done by libgcc, and a multiply is the $$mulI
// millicode routine instead of xmpyu.  The Linux kernel and palo are built
// this way, since neither saves the floating-point registers.
def FeatureSoftFloat : SubtargetFeature<"soft-float", "UseSoftFloat", "true",
    "Use no floating-point register">;
