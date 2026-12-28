//===-- IC10FrameLowering.cpp - IC10 frame lowering -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10FrameLowering.h"
#include "IC10.h"
#include "IC10Subtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/IR/DiagnosticInfo.h"

using namespace llvm;

// The frame of the entry function is static. Any other function that calls or
// needs memory pushes ra and then reserves its frame:
//
//   | ra | callee-saved registers | frame objects, StackSize cells | <- sp
//
static bool needsFrame(const MachineFunction &MF) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MFI.hasCalls() || MFI.getStackSize() != 0;
}

// Callee-saved registers are pushed, which takes half the lines of a store to
// the frame. They need no frame index then.
bool IC10FrameLowering::assignCalleeSavedSpillSlots(
    MachineFunction &MF, const TargetRegisterInfo *TRI,
    std::vector<CalleeSavedInfo> &CSI) const {
  return true;
}

bool IC10FrameLowering::spillCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
    ArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  const TargetInstrInfo &TII = *MBB.getParent()->getSubtarget().getInstrInfo();
  for (const CalleeSavedInfo &CS : CSI)
    BuildMI(MBB, I, DebugLoc(), TII.get(IC10::PUSH))
        .addReg(CS.getReg(), RegState::Kill)
        .setMIFlag(MachineInstr::FrameSetup);
  return true;
}

bool IC10FrameLowering::restoreCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
    MutableArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  const TargetInstrInfo &TII = *MBB.getParent()->getSubtarget().getInstrInfo();
  for (const CalleeSavedInfo &CS : reverse(CSI))
    BuildMI(MBB, I, DebugLoc(), TII.get(IC10::POP), CS.getReg())
        .setMIFlag(MachineInstr::FrameDestroy);
  return true;
}

void IC10FrameLowering::emitPrologue(MachineFunction &MF,
                                     MachineBasicBlock &MBB) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  MachineBasicBlock::iterator I = MBB.begin();
  DebugLoc DL;

  if (MFI.hasVarSizedObjects())
    MF.getFunction().getContext().diagnose(DiagnosticInfoUnsupported(
        MF.getFunction(), "variable-sized stack objects are not supported"));

  if (isIC10EntryFunction(MF.getFunction())) {
    // The chip keeps sp across restarts, so it has to be set.
    if (MFI.hasCalls())
      BuildMI(MBB, I, DL, TII.get(IC10::MOVEI), IC10::SP)
          .addExternalSymbol(IC10StackStartSymbol);
    return;
  }

  if (!needsFrame(MF))
    return;
  BuildMI(MBB, I, DL, TII.get(IC10::PUSH)).addReg(IC10::RA);
  while (I != MBB.end() && I->getFlag(MachineInstr::FrameSetup))
    ++I;
  if (uint64_t Size = MFI.getStackSize())
    BuildMI(MBB, I, DL, TII.get(IC10::ADD), IC10::SP)
        .addReg(IC10::SP)
        .addImm(Size);
}

void IC10FrameLowering::emitEpilogue(MachineFunction &MF,
                                     MachineBasicBlock &MBB) const {
  if (isIC10EntryFunction(MF.getFunction()) || !needsFrame(MF))
    return;
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  MachineBasicBlock::iterator I = MBB.getFirstTerminator();
  DebugLoc DL = I != MBB.end() ? I->getDebugLoc() : DebugLoc();
  BuildMI(MBB, I, DL, TII.get(IC10::POP), IC10::RA);
  --I;
  while (I != MBB.begin() && std::prev(I)->getFlag(MachineInstr::FrameDestroy))
    --I;
  if (uint64_t Size = MF.getFrameInfo().getStackSize())
    BuildMI(MBB, I, DL, TII.get(IC10::SUB), IC10::SP)
        .addReg(IC10::SP)
        .addImm(Size);
}

MachineBasicBlock::iterator IC10FrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  // Arguments travel in registers only.
  return MBB.erase(I);
}
