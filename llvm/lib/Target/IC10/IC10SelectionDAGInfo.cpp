//===-- IC10SelectionDAGInfo.cpp - IC10 SelectionDAG node info -*- C++ -*-===//
//
// Part of llvm-ic10, based on code of the LLVM Project,
// under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "IC10SelectionDAGInfo.h"
#include "llvm/CodeGen/SelectionDAG.h"

#define GET_SDNODE_DESC
#include "IC10GenSDNodeInfo.inc"

using namespace llvm;

IC10SelectionDAGInfo::IC10SelectionDAGInfo()
    : SelectionDAGGenTargetInfo(IC10GenSDNodeInfo) {}

// The element types are not known here, and a cell holds a whole value. So a
// copy moves every cell of the range as it is, whatever it holds.
SDValue IC10SelectionDAGInfo::EmitTargetCodeForMemcpy(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Chain, SDValue Dst, SDValue Src,
    SDValue Size, Align DstAlign, Align SrcAlign, bool IsVolatile,
    bool AlwaysInline, MachinePointerInfo DstPtrInfo,
    MachinePointerInfo SrcPtrInfo) const {
  return DAG.getNode(IC10ISD::MEMCPY, DL, MVT::Other, Chain, Dst, Src, Size);
}

// Right for zero and for arrays of bytes.
SDValue IC10SelectionDAGInfo::EmitTargetCodeForMemset(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Chain, SDValue Dst,
    SDValue Byte, SDValue Size, Align Alignment, bool IsVolatile,
    bool AlwaysInline, MachinePointerInfo DstPtrInfo) const {
  Byte = DAG.getNode(ISD::AND, DL, MVT::i32,
                     DAG.getAnyExtOrTrunc(Byte, DL, MVT::i32),
                     DAG.getConstant(255, DL, MVT::i32));
  return DAG.getNode(IC10ISD::MEMSET, DL, MVT::Other, Chain, Dst, Byte, Size);
}
