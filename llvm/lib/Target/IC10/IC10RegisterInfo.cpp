//===-- IC10RegisterInfo.cpp - IC10 register information -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10RegisterInfo.h"
#include "IC10.h"
#include "IC10Subtarget.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/IR/Function.h"

#define GET_REGINFO_TARGET_DESC
#include "IC10GenRegisterInfo.inc"

using namespace llvm;

IC10RegisterInfo::IC10RegisterInfo() : IC10GenRegisterInfo(IC10::RA) {}

const uint32_t *
IC10RegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                       CallingConv::ID) const {
  return CSR_IC10_RegMask;
}

const MCPhysReg *
IC10RegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  if (MF && isIC10EntryFunction(MF->getFunction()))
    return CSR_None_SaveList;
  return CSR_IC10_SaveList;
}

BitVector IC10RegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  Reserved.set(IC10::SP);
  // Holds the return line, and frame addresses once the line is saved.
  Reserved.set(IC10::RA);
  return Reserved;
}

Register IC10RegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  return IC10::SP;
}

bool IC10RegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                           int SPAdj, unsigned FIOperandNum,
                                           RegScavenger *RS) const {
  MachineInstr &MI = *II;
  MachineFunction &MF = *MI.getMF();
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  MachineOperand &Base = MI.getOperand(FIOperandNum);
  MachineOperand &Off = MI.getOperand(FIOperandNum + 1);
  int64_t Offset = MFI.getObjectOffset(Base.getIndex()) + Off.getImm();
  Off.setImm(0);

  if (isIC10EntryFunction(MF.getFunction())) {
    Base.ChangeToImmediate(
        getIC10FirstFreeCell(*MF.getFunction().getParent()) + Offset);
    if (MI.getOpcode() == IC10::LEA) {
      MI.setDesc(MF.getSubtarget().getInstrInfo()->get(IC10::MOVEI));
      MI.removeOperand(FIOperandNum + 1);
    }
    return false;
  }

  // The stack grows up, so the frame lies right below sp.
  Offset -= int64_t(MFI.getStackSize());
  if (MI.getOpcode() == IC10::LEA) {
    Base.ChangeToRegister(IC10::SP, /*isDef=*/false);
    Off.setImm(Offset);
    return false;
  }
  // Every function with a frame saves ra on entry, so ra is free here.
  BuildMI(*MI.getParent(), II, MI.getDebugLoc(),
          MF.getSubtarget().getInstrInfo()->get(IC10::ADD), IC10::RA)
      .addReg(IC10::SP)
      .addImm(Offset);
  Base.ChangeToRegister(IC10::RA, /*isDef=*/false, /*isImp=*/false,
                        /*isKill=*/true);
  return false;
}
