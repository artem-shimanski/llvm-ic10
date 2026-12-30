//===-- IC10PortBranches.cpp - Branches on ports -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Whether something is on a port is known to the compiler only as a line of
// assembly, `sdse r0 d0`. If all that follows is a branch on r0, this pass
// makes one line of both: `bdse d0 target` or `bdns d0 target`.
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "IC10InstrInfo.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/InlineAsm.h"

using namespace llvm;

#define DEBUG_TYPE "ic10-port-branches"

namespace {
class IC10PortBranches : public MachineFunctionPass {
public:
  static char ID;
  IC10PortBranches() : MachineFunctionPass(ID) {}

  StringRef getPassName() const override { return "IC10 Port Branches"; }
  bool runOnMachineFunction(MachineFunction &MF) override;
};
} // namespace

char IC10PortBranches::ID = 0;

INITIALIZE_PASS(IC10PortBranches, DEBUG_TYPE, "IC10 Port Branches", false,
                false)

FunctionPass *llvm::createIC10PortBranchesPass() {
  return new IC10PortBranches();
}

/// The port that MI tests, as the first operand of a branch, if MI is a line
/// that ic10.h or IC10DeviceCalls.cpp writes for is_connected.
static std::optional<MachineOperand> getTestedPort(const MachineInstr &MI) {
  if (!MI.isInlineAsm())
    return std::nullopt;
  StringRef Text = MI.getOperand(InlineAsm::MIOp_AsmString).getSymbolName();
  if (!Text.consume_front("sdse $0 d"))
    return std::nullopt;
  // The flags of the result, the result, the flags of the port, the port.
  constexpr unsigned PortIndex = InlineAsm::MIOp_FirstOperand + 3;
  if (Text == "$1" && MI.getNumOperands() > PortIndex &&
      MI.getOperand(PortIndex).isReg())
    return MI.getOperand(PortIndex);
  if (Text == "b")
    return MachineOperand::CreateImm(-1);
  if (Text.size() == 1 && Text[0] >= '0' && Text[0] <= '5')
    return MachineOperand::CreateImm(Text[0] - '0');
  return std::nullopt;
}

static bool foldTest(MachineInstr &Branch, MachineRegisterInfo &MRI) {
  using namespace IC10::CC;
  const MachineOperand &Value = Branch.getOperand(0),
                       &Zero = Branch.getOperand(1);
  unsigned CC = Branch.getOperand(2).getImm() & ~NoNaNs;
  if (!Value.isReg() || !Value.getReg().isVirtual() ||
      !((Zero.isImm() && Zero.getImm() == 0) ||
        (Zero.isFPImm() && Zero.getFPImm()->isZero())) ||
      (CC != EQ && CC != NE))
    return false;

  // Copies in between disappear, too.
  SmallVector<std::pair<MachineInstr *, Register>, 4> Dead;
  MachineInstr *Test = nullptr;
  for (Register Reg = Value.getReg(); !Test;) {
    if (!Reg.isVirtual() || !MRI.hasOneNonDBGUse(Reg))
      return false;
    MachineInstr *Def = MRI.getUniqueVRegDef(Reg);
    if (!Def || Def->getParent() != Branch.getParent())
      return false;
    Dead.push_back({Def, Reg});
    if (Def->isCopy())
      Reg = Def->getOperand(1).getReg();
    else
      Test = Def;
  }
  std::optional<MachineOperand> Port = getTestedPort(*Test);
  if (!Port)
    return false;
  // The test moves down to the branch, so nothing there may take time or touch
  // the devices.
  for (auto I = std::next(Test->getIterator()); &*I != &Branch; ++I)
    if (I->isInlineAsm() || I->isCall() || I->hasUnmodeledSideEffects())
      return false;

  if (Port->isReg()) {
    if (!Port->getReg().isVirtual())
      return false;
    MRI.clearKillFlags(Port->getReg());
    Branch.getOperand(0).setReg(Port->getReg());
    Branch.getOperand(0).setIsKill(false);
  } else {
    Branch.getOperand(0).ChangeToImmediate(Port->getImm());
  }
  Branch.getOperand(1).ChangeToImmediate(0);
  Branch.getOperand(2).setImm(CC == NE ? Connected : NotConnected);
  for (auto [MI, Reg] : Dead) {
    MRI.markUsesInDebugValueAsUndef(Reg);
    MI->eraseFromParent();
  }
  return true;
}

bool IC10PortBranches::runOnMachineFunction(MachineFunction &MF) {
  MachineRegisterInfo &MRI = MF.getRegInfo();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : MBB.terminators())
      if (MI.getOpcode() == IC10::BCC)
        Changed |= foldTest(MI, MRI);
  return Changed;
}
