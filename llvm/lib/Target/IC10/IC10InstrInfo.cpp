//===-- IC10InstrInfo.cpp - IC10 instruction information -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10InstrInfo.h"
#include "IC10.h"
#include "IC10Subtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"

#define GET_INSTRINFO_CTOR_DTOR
#include "IC10GenInstrInfo.inc"

using namespace llvm;

IC10InstrInfo::IC10InstrInfo(const IC10Subtarget &STI)
    : IC10GenInstrInfo(STI, RI, IC10::ADJCALLSTACKDOWN, IC10::ADJCALLSTACKUP) {}

void IC10InstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator I,
                                const DebugLoc &DL, Register DestReg,
                                Register SrcReg, bool KillSrc,
                                bool RenamableDest, bool RenamableSrc) const {
  BuildMI(MBB, I, DL, get(IC10::MOVE), DestReg)
      .addReg(SrcReg, getKillRegState(KillSrc));
}

static MachineMemOperand *getSlotMemOperand(MachineFunction &MF, int FI,
                                            MachineMemOperand::Flags Flags) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MF.getMachineMemOperand(MachinePointerInfo::getFixedStack(MF, FI),
                                 Flags, MFI.getObjectSize(FI),
                                 MFI.getObjectAlign(FI));
}

void IC10InstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator I, Register SrcReg,
    bool IsKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    MachineInstr::MIFlag Flags) const {
  BuildMI(MBB, I, DebugLoc(), get(IC10::POKE))
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addReg(SrcReg, getKillRegState(IsKill))
      .addMemOperand(getSlotMemOperand(*MBB.getParent(), FrameIndex,
                                       MachineMemOperand::MOStore))
      .setMIFlag(Flags);
}

void IC10InstrInfo::loadRegFromStackSlot(MachineBasicBlock &MBB,
                                         MachineBasicBlock::iterator I,
                                         Register DestReg, int FrameIndex,
                                         const TargetRegisterClass *RC,
                                         Register VReg, unsigned SubReg,
                                         MachineInstr::MIFlag Flags) const {
  BuildMI(MBB, I, DebugLoc(), get(IC10::GET), DestReg)
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addMemOperand(getSlotMemOperand(*MBB.getParent(), FrameIndex,
                                       MachineMemOperand::MOLoad))
      .setMIFlag(Flags);
}

Register IC10InstrInfo::isLoadFromStackSlot(const MachineInstr &MI,
                                            int &FrameIndex) const {
  if (MI.getOpcode() != IC10::GET || !MI.getOperand(1).isFI() ||
      MI.getOperand(2).getImm() != 0)
    return Register();
  FrameIndex = MI.getOperand(1).getIndex();
  return MI.getOperand(0).getReg();
}

Register IC10InstrInfo::isStoreToStackSlot(const MachineInstr &MI,
                                           int &FrameIndex) const {
  if (MI.getOpcode() != IC10::POKE || !MI.getOperand(0).isFI() ||
      MI.getOperand(1).getImm() != 0 || !MI.getOperand(2).isReg())
    return Register();
  FrameIndex = MI.getOperand(0).getIndex();
  return MI.getOperand(2).getReg();
}

// Cond holds the first three operands of BCC: both values and the condition.
bool IC10InstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                  MachineBasicBlock *&TBB,
                                  MachineBasicBlock *&FBB,
                                  SmallVectorImpl<MachineOperand> &Cond,
                                  bool AllowModify) const {
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    if (!isUnpredicatedTerminator(*I))
      break;
    if (I->getOpcode() == IC10::J) {
      // Whatever follows an unconditional jump is dead.
      if (AllowModify)
        MBB.erase(std::next(I), MBB.end());
      Cond.clear();
      FBB = nullptr;
      TBB = I->getOperand(0).getMBB();
      continue;
    }
    if (I->getOpcode() != IC10::BCC || !Cond.empty())
      return true;
    FBB = TBB;
    TBB = I->getOperand(3).getMBB();
    Cond.append({I->getOperand(0), I->getOperand(1), I->getOperand(2)});
  }
  return false;
}

unsigned IC10InstrInfo::removeBranch(MachineBasicBlock &MBB,
                                     int *BytesRemoved) const {
  unsigned Count = 0;
  int Lines = 0;
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    if (I->getOpcode() != IC10::J && I->getOpcode() != IC10::BCC)
      break;
    Lines += get(I->getOpcode()).getSize();
    I->eraseFromParent();
    I = MBB.end();
    ++Count;
  }
  if (BytesRemoved)
    *BytesRemoved = Lines;
  return Count;
}

unsigned IC10InstrInfo::insertBranch(
    MachineBasicBlock &MBB, MachineBasicBlock *TBB, MachineBasicBlock *FBB,
    ArrayRef<MachineOperand> Cond, const DebugLoc &DL, int *BytesAdded) const {
  assert(TBB && "insertBranch must not be told to insert a fallthrough");
  unsigned Count = 0;
  int Lines = 0;
  if (!Cond.empty()) {
    MachineInstrBuilder MIB = BuildMI(&MBB, DL, get(IC10::BCC));
    for (MachineOperand MO : Cond) {
      // The values may live on in the successors.
      if (MO.isReg())
        MO.setIsKill(false);
      MIB.add(MO);
    }
    MIB.addMBB(TBB);
    Lines += get(IC10::BCC).getSize();
    ++Count;
    TBB = FBB;
  }
  if (TBB) {
    BuildMI(&MBB, DL, get(IC10::J)).addMBB(TBB);
    Lines += get(IC10::J).getSize();
    ++Count;
  }
  if (BytesAdded)
    *BytesAdded = Lines;
  return Count;
}

bool IC10InstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  assert(Cond.size() == 3 && "invalid IC10 branch condition");
  Cond[2].setImm(IC10::CC::getOpposite(Cond[2].getImm()));
  return false;
}
