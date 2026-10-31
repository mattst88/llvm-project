//===--- PARISC.cpp - PA-RISC Helpers for Tools -----------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "PARISC.h"
#include "clang/Basic/DiagnosticDriver.h"
#include "clang/Driver/Driver.h"
#include "clang/Options/Options.h"
#include "llvm/ADT/StringSwitch.h"

using namespace clang::driver;
using namespace clang::driver::tools;
using namespace clang;
using namespace llvm::opt;

/// GCC spells the processor names for -mschedule= without the "pa" prefix and
/// with an upper-case model suffix.  Translate them to the names LLVM's
/// ProcessorModel records use; anything else is passed through untouched so
/// that -mcpu=pa8000 works directly too.
static llvm::StringRef normalizeCPUName(llvm::StringRef Name) {
  return llvm::StringSwitch<llvm::StringRef>(Name.lower())
      .Case("700", "pa7000")
      .Case("7100", "pa7100")
      .Case("7100lc", "pa7100lc")
      .Case("7200", "pa7200")
      .Case("7300", "pa7300lc")
      .Case("7300lc", "pa7300lc")
      .Case("8000", "pa8000")
      .Default(Name);
}

std::string parisc::getPARISCTargetCPU(const Driver &D, const ArgList &Args,
                                       const llvm::Triple &Triple) {
  // -mcpu= is clang's spelling; -mschedule= is GCC's and means the same thing
  // for our purposes.  Whichever comes last on the command line wins.
  if (const Arg *A =
          Args.getLastArg(options::OPT_mcpu_EQ, options::OPT_mschedule_EQ))
    return std::string(normalizeCPUName(A->getValue()));

  // The wide ABI only runs on PA-RISC 2.0 hardware.
  if (Triple.getArch() == llvm::Triple::hppa64)
    return "pa8000";
  // As for GCC, -march=2.0 also schedules for the PA-8000 line.
  if (const Arg *A = Args.getLastArg(options::OPT_march_EQ))
    if (A->getValue() == llvm::StringRef("2.0"))
      return "pa8000";
  return "generic";
}

void parisc::getPARISCTargetFeatures(const Driver &D,
                                     const llvm::Triple &Triple,
                                     const ArgList &Args,
                                     std::vector<llvm::StringRef> &Features) {
  // -march= selects the architecture level independently of the processor to
  // schedule for, exactly as it does for GCC.
  if (const Arg *A = Args.getLastArg(options::OPT_march_EQ)) {
    llvm::StringRef Arch = A->getValue();
    if (Arch == "2.0")
      Features.push_back("+pa20");
    else if (Arch == "1.0" || Arch == "1.1")
      Features.push_back("-pa20");
    else
      D.Diag(diag::err_drv_clang_unsupported)
          << (A->getSpelling() + Arch).str();
  }

  // -mlong-calls selects the absolute ldil/ldo/bve long-call sequence; the
  // default (or -mno-long-calls) uses the stubbable PCREL22F b,l form that the
  // linker/module loader can route through a %dp-switching stub (needed for
  // loadable modules).  The Linux kernel builds vmlinux with -mlong-calls and
  // modules without it.
  if (const Arg *A = Args.getLastArg(options::OPT_mlong_calls,
                                     options::OPT_mno_long_calls)) {
    if (A->getOption().matches(options::OPT_mlong_calls))
      Features.push_back("+long-calls");
    else
      Features.push_back("-long-calls");
  }

  // -mdisable-fpregs and -msoft-float are one option to GCC: no floating-point
  // register is used, for floating-point values or for anything else.  It is
  // how code that runs without the floating-point registers saved, a kernel
  // or a boot loader, is built.
  if (const Arg *A = Args.getLastArg(
          options::OPT_mdisable_fpregs, options::OPT_mno_disable_fpregs,
          options::OPT_msoft_float, options::OPT_mno_soft_float,
          options::OPT_mhard_float)) {
    if (A->getOption().matches(options::OPT_mdisable_fpregs) ||
        A->getOption().matches(options::OPT_msoft_float))
      Features.push_back("+soft-float");
    else
      Features.push_back("-soft-float");
  }
}
