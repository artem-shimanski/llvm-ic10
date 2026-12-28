//===-- IC10ISelDAGToDAG.cpp - IC10 instruction selection -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10.h"
#include "IC10TargetMachine.h"
#include "llvm/CodeGen/SelectionDAGISel.h"

using namespace llvm;

#define DEBUG_TYPE "ic10-isel"
#define PASS_NAME "IC10 DAG->DAG Pattern Instruction Selection"

namespace {

class IC10DAGToDAGISel : public SelectionDAGISel {
public:
  IC10DAGToDAGISel() = delete;
  explicit IC10DAGToDAGISel(IC10TargetMachine &TM) : SelectionDAGISel(TM) {}

private:
#include "IC10GenDAGISel.inc"

  void Select(SDNode *N) override;

  /// Match an operand that may be a register or a number.
  bool selectValue(SDValue N, SDValue &V);
  /// Match a cell address: a value, or a frame index with an offset.
  bool selectAddr(SDValue N, SDValue &Base, SDValue &Off);
};

class IC10DAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;
  explicit IC10DAGToDAGISelLegacy(IC10TargetMachine &TM)
      : SelectionDAGISelLegacy(ID, std::make_unique<IC10DAGToDAGISel>(TM)) {}
};
} // namespace

char IC10DAGToDAGISelLegacy::ID = 0;

INITIALIZE_PASS(IC10DAGToDAGISelLegacy, DEBUG_TYPE, PASS_NAME, false, false)

bool IC10DAGToDAGISel::selectValue(SDValue N, SDValue &V) {
  SDLoc DL(N);
  if (auto *C = dyn_cast<ConstantSDNode>(N)) {
    V = CurDAG->getSignedTargetConstant(C->getSExtValue(), DL,
                                        N.getValueType());
    return true;
  }
  if (auto *C = dyn_cast<ConstantFPSDNode>(N)) {
    // The game stops the chip on a literal NaN.
    if (!C->isNaN()) {
      V = CurDAG->getTargetConstantFP(C->getValueAPF(), DL, N.getValueType());
      return true;
    }
  }
  V = N.getOpcode() == IC10ISD::WRAPPER ? N.getOperand(0) : N;
  return true;
}

bool IC10DAGToDAGISel::selectAddr(SDValue N, SDValue &Base, SDValue &Off) {
  SDLoc DL(N);
  int64_t Offset = 0;
  SDValue Ptr = N;
  if (CurDAG->isBaseWithConstantOffset(N) ||
      (N.getOpcode() == ISD::PTRADD && isa<ConstantSDNode>(N.getOperand(1)))) {
    Ptr = N.getOperand(0);
    Offset = cast<ConstantSDNode>(N.getOperand(1))->getSExtValue();
  }
  if (auto *FI = dyn_cast<FrameIndexSDNode>(Ptr)) {
    Base = CurDAG->getTargetFrameIndex(FI->getIndex(), MVT::i32);
    Off = CurDAG->getSignedTargetConstant(Offset, DL, MVT::i32);
    return true;
  }
  Off = CurDAG->getTargetConstant(0, DL, MVT::i32);
  return selectValue(N, Base);
}

void IC10DAGToDAGISel::Select(SDNode *N) {
  if (N->isMachineOpcode()) {
    N->setNodeId(-1);
    return;
  }

  SDLoc DL(N);
  EVT VT = N->getValueType(0);
  switch (N->getOpcode()) {
  case ISD::Constant:
  case ISD::ConstantFP:
  case IC10ISD::WRAPPER: {
    SDValue V;
    if (auto *C = dyn_cast<ConstantFPSDNode>(N); C && C->isNaN())
      V = CurDAG->getTargetConstantFP(C->getValueAPF(), DL, VT);
    else
      selectValue(SDValue(N, 0), V);
    ReplaceNode(N, CurDAG->getMachineNode(IC10::MOVEI, DL, VT, V));
    return;
  }
  case ISD::FrameIndex: {
    SDValue Base, Off;
    selectAddr(SDValue(N, 0), Base, Off);
    ReplaceNode(N, CurDAG->getMachineNode(IC10::LEA, DL, VT, Base, Off));
    return;
  }
  case ISD::PTRADD:
    if (isa<FrameIndexSDNode>(N->getOperand(0)) &&
        isa<ConstantSDNode>(N->getOperand(1))) {
      SDValue Base, Off;
      selectAddr(SDValue(N, 0), Base, Off);
      ReplaceNode(N, CurDAG->getMachineNode(IC10::LEA, DL, VT, Base, Off));
      return;
    }
    break;
  case IC10ISD::CALL: {
    // Chain, callee, register mask, argument registers, glue.
    SmallVector<SDValue, 12> Ops;
    bool HasGlue = N->getGluedNode() != nullptr;
    for (unsigned I = 1, E = N->getNumOperands() - HasGlue; I != E; ++I)
      Ops.push_back(N->getOperand(I));
    Ops.push_back(N->getOperand(0));
    if (HasGlue)
      Ops.push_back(N->getOperand(N->getNumOperands() - 1));
    ReplaceNode(N, CurDAG->getMachineNode(IC10::JAL, DL, N->getVTList(), Ops));
    return;
  }
  case IC10ISD::RET: {
    SmallVector<SDValue, 8> Ops;
    bool HasGlue = N->getGluedNode() != nullptr;
    for (unsigned I = 1, E = N->getNumOperands() - HasGlue; I != E; ++I)
      Ops.push_back(N->getOperand(I));
    Ops.push_back(N->getOperand(0));
    if (HasGlue)
      Ops.push_back(N->getOperand(N->getNumOperands() - 1));
    unsigned Opc =
        isIC10EntryFunction(MF->getFunction()) ? IC10::RETMAIN : IC10::RET;
    ReplaceNode(N, CurDAG->getMachineNode(Opc, DL, MVT::Other, Ops));
    return;
  }
  default:
    break;
  }
  SelectCode(N);
}

FunctionPass *llvm::createIC10ISelDagLegacyPass(IC10TargetMachine &TM) {
  return new IC10DAGToDAGISelLegacy(TM);
}
