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

def FeaturePA20 : SubtargetFeature<"pa20", "HasPA20", "false",
    "Enable PA 2.0 instruction set">;
