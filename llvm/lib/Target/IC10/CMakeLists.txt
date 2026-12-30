add_llvm_component_group(IC10)

set(LLVM_TARGET_DEFINITIONS IC10.td)

tablegen(LLVM IC10GenAsmWriter.inc -gen-asm-writer)
tablegen(LLVM IC10GenCallingConv.inc -gen-callingconv)
tablegen(LLVM IC10GenDAGISel.inc -gen-dag-isel)
tablegen(LLVM IC10GenInstrInfo.inc -gen-instr-info)
tablegen(LLVM IC10GenRegisterInfo.inc -gen-register-info)
tablegen(LLVM IC10GenSDNodeInfo.inc -gen-sd-node-info)
tablegen(LLVM IC10GenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(IC10CommonTableGen)

add_llvm_target(IC10CodeGen
  IC10AsmPrinter.cpp
  IC10DeviceCalls.cpp
  IC10FloatBits.cpp
  IC10FrameLowering.cpp
  IC10InstrInfo.cpp
  IC10ISelDAGToDAG.cpp
  IC10ISelLowering.cpp
  IC10Links.cpp
  IC10OverflowChecks.cpp
  IC10PortBranches.cpp
  IC10RegisterInfo.cpp
  IC10SelectionDAGInfo.cpp
  IC10Subtarget.cpp
  IC10TargetMachine.cpp
  IC10WidenBooleans.cpp

  LINK_COMPONENTS
  Analysis
  AsmPrinter
  CodeGen
  CodeGenTypes
  Core
  IC10Desc
  IC10Info
  IPO
  MC
  Passes
  SelectionDAG
  Support
  Target
  TargetParser

  ADD_TO_COMPONENT
  IC10
  )

add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
