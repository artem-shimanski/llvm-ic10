// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The world around the chip, for runs without the game. A program describes it
// in a function with this name:
//
//     enum World { static var room = 290.0 }
//
//     @_cdecl("ic10_simulation") func simulation() {
//       World.room += Sim.d1.on ? 0.5 : -0.2
//       Sim.d0.temperature = World.room
//     }
//
// It runs before every tick. In a build for IC10 it has to compile, but nothing
// of it gets into the program. Keep its state in static variables: variables of
// the program itself belong to the chip.

#if !IC10
import IC10Simulator
#endif

/// A device as the world sees it.
public struct SimDevice: LogicValues {
#if IC10
  public subscript(type: LogicType) -> Double {
    get { 0 }
    nonmutating set {}
  }
  public func slot(_ index: Int) -> SimSlot { SimSlot() }
#else
  let device: OpaquePointer?

  public subscript(type: LogicType) -> Double {
    get { sim_get_value(device, -1, text(type.name)) }
    nonmutating set { sim_set_value(device, -1, text(type.name), newValue) }
  }
  public func slot(_ index: Int) -> SimSlot {
    SimSlot(device: device, index: Int32(index))
  }
#endif
}

public struct SimSlot: SlotValues {
#if IC10
  public subscript(type: SlotType) -> Double {
    get { 0 }
    nonmutating set {}
  }
#else
  let device: OpaquePointer?
  let index: Int32

  public subscript(type: SlotType) -> Double {
    get { sim_get_value(device, index, text(type.name)) }
    nonmutating set { sim_set_value(device, index, text(type.name), newValue) }
  }
#endif
}

public enum Sim {
#if IC10
  public static var d0: SimDevice { SimDevice() }
  public static var d1: SimDevice { SimDevice() }
  public static var d2: SimDevice { SimDevice() }
  public static var d3: SimDevice { SimDevice() }
  public static var d4: SimDevice { SimDevice() }
  public static var d5: SimDevice { SimDevice() }
  public static var db: SimDevice { SimDevice() }
  public static var ticks: Int { 0 }
  public static var time: Double { 0 }
  public static func add(_ prefab: StaticString, name: StaticString? = nil) -> SimDevice {
    SimDevice()
  }
  public static func connect(_ port: SimDevice, _ device: SimDevice?) {}
  public static func check(_ condition: Bool, _ message: StaticString = "check failed") {}
#else
  public static var d0: SimDevice { SimDevice(device: IC10Simulator.d0) }
  public static var d1: SimDevice { SimDevice(device: IC10Simulator.d1) }
  public static var d2: SimDevice { SimDevice(device: IC10Simulator.d2) }
  public static var d3: SimDevice { SimDevice(device: IC10Simulator.d3) }
  public static var d4: SimDevice { SimDevice(device: IC10Simulator.d4) }
  public static var d5: SimDevice { SimDevice(device: IC10Simulator.d5) }
  public static var db: SimDevice { SimDevice(device: IC10Simulator.db) }
  /// Complete ticks since the start.
  public static var ticks: Int { Int(sim_ticks()) }
  /// The same in seconds.
  public static var time: Double { sim_time() }

  /// Puts one more device on the data network. Do it once: if Sim.ticks == 0 ...
  public static func add(_ prefab: StaticString, name: StaticString? = nil) -> SimDevice {
    SimDevice(device: sim_add(text(prefab), name.map(text)))
  }
  /// Puts a device of `add` on a port. nil leaves the port empty.
  public static func connect(_ port: SimDevice, _ device: SimDevice?) {
    sim_connect(port.device, device?.device)
  }
  /// Stops the run with an error if the condition is false.
  public static func check(
    _ condition: Bool, _ message: StaticString = "check failed",
    file: StaticString = #file, line: Int32 = #line
  ) {
    if !condition { sim_stop(text(file), line, text(message)) }
  }
#endif
}
