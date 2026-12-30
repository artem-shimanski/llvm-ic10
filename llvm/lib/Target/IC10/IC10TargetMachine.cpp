//===-- IC10TargetMachine.cpp - IC10 target machine -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10TargetMachine.h"
#include "IC10.h"
#include "IC10IRPasses.h"
#include "IC10TargetTransformInfo.h"
#include "TargetInfo/IC10TargetInfo.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/Function.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/Compiler.h"
#include "llvm/Transforms/IPO/GlobalDCE.h"

using namespace llvm;

extern "C" LLVM_ABI LLVM_EXTERNAL_VISIBILITY void LLVMInitializeIC10Target() {
  RegisterTargetMachine<IC10TargetMachine> X(getTheIC10Target());
  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeIC10AsmPrinterPass(PR);
  initializeIC10DAGToDAGISelLegacyPass(PR);
  initializeIC10DeviceCallsPass(PR);
  initializeIC10OverflowChecksPass(PR);
  initializeIC10PortBranchesPass(PR);
  initializeIC10WidenBooleansPass(PR);
}

bool llvm::isIC10EntryFunction(const Function &F) {
  return F.getName() == "main";
}

IC10TargetMachine::IC10TargetMachine(const Target &T, const Triple &TT,
                                     StringRef CPU, StringRef FS,
                                     const TargetOptions &Options,
                                     std::optional<Reloc::Model> RM,
                                     std::optional<CodeModel::Model> CM,
                                     CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, TT.computeDataLayout(), TT, CPU, FS, Options,
                               Reloc::Static,
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      TLOF(std::make_unique<TargetLoweringObjectFileELF>()),
      Subtarget(TT, CPU.empty() ? "generic" : CPU, FS, *this) {
  // Code after a point that is never reached would run into the next function.
  this->Options.TrapUnreachable = true;
  this->Options.NoTrapAfterNoreturn = true;
  initAsmInfo();
}

TargetTransformInfo
IC10TargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<IC10TTIImpl>(this, F));
}

void IC10TargetMachine::registerPassBuilderCallbacks(PassBuilder &PB) {
  PB.registerPipelineStartEPCallback(
      [this](ModulePassManager &PM, OptimizationLevel) {
        PM.addPass(IC10PreparePass(createDataLayout()));
        // Runtime functions that the program does not need may do things that
        // IC10 cannot.
        PM.addPass(GlobalDCEPass());
        PM.addPass(IC10FloatBitsPass(/*BeforeOptimizer=*/true));
      });
  PB.registerOptimizerLastEPCallback(
      [](ModulePassManager &PM, OptimizationLevel, ThinOrFullLTOPhase) {
        PM.addPass(IC10CheckHeapPass());
        PM.addPass(IC10FloatBitsPass(/*BeforeOptimizer=*/false));
      });
}

namespace {
class IC10PassConfig : public TargetPassConfig {
public:
  IC10PassConfig(IC10TargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {
    // There are no addressing modes to save on, and rewritten induction
    // variables lose the flags that make 32-bit wraps unnecessary.
    EnableLoopStrengthReduce = false;
  }

  void addIRPasses() override {
    addPass(createIC10DeviceCallsPass());
    addPass(createAtomicExpandLegacyPass());
    TargetPassConfig::addIRPasses();
  }
  bool addPreISel() override {
    addPass(createIC10OverflowChecksPass());
    if (getOptLevel() != CodeGenOptLevel::None)
      addPass(createIC10WidenBooleansPass());
    return false;
  }
  bool addInstSelector() override {
    addPass(createIC10ISelDagLegacyPass(getTM<IC10TargetMachine>()));
    return false;
  }
  void addPreRegAlloc() override {
    if (getOptLevel() != CodeGenOptLevel::None)
      addPass(createIC10PortBranchesPass());
  }
};
} // namespace

TargetPassConfig *IC10TargetMachine::createPassConfig(PassManagerBase &PM) {
  return new IC10PassConfig(*this, PM);
}
