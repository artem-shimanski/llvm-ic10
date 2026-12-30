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
//
// A project of several chips has a main.swift instead: see Sim.chip.

#if !IC10
import IC10Simulator
#endif

/// A device as the world sees it: ``Sim/d0`` or a result of ``Sim/add(_:name:)``.
///
/// Set what the program is to read and read what it has written. In a build for the
/// chip all of this does nothing.
public struct SimDevice: LogicValues {
#if IC10
  public subscript(type: LogicType) -> Double {
    get { 0 }
    nonmutating set {}
  }
  public func slot(_ index: Int) -> SimSlot { SimSlot() }
#else
  let device: OpaquePointer?

  /// A value by its name. One that nobody has set stops the run for a device from
  /// ``Sim/add(_:name:)`` and is 0 for a port with nothing else on it.
  public subscript(type: LogicType) -> Double {
    get { sim_get_value(device, -1, text(type.name)) }
    nonmutating set { sim_set_value(device, -1, text(type.name), newValue) }
  }
  /// A slot of the device, from 0.
  public func slot(_ index: Int) -> SimSlot {
    SimSlot(device: device, index: Int32(index))
  }
#endif
}

/// A slot of a device as the world sees it, from ``SimDevice/slot(_:)``.
public struct SimSlot: SlotValues {
#if IC10
  public subscript(type: SlotType) -> Double {
    get { 0 }
    nonmutating set {}
  }
#else
  let device: OpaquePointer?
  let index: Int32

  /// A value of the slot by its name.
  public subscript(type: SlotType) -> Double {
    get { sim_get_value(device, index, text(type.name)) }
    nonmutating set { sim_set_value(device, index, text(type.name), newValue) }
  }
#endif
}

/// A chip of a project: its ports and its housing, as the world sees them. It comes
/// from ``Sim/chip(_:named:housing:)``.
public struct SimChip {
#if IC10
  public var d0: SimDevice { SimDevice() }
  public var d1: SimDevice { SimDevice() }
  public var d2: SimDevice { SimDevice() }
  public var d3: SimDevice { SimDevice() }
  public var d4: SimDevice { SimDevice() }
  public var d5: SimDevice { SimDevice() }
  public var db: SimDevice { SimDevice() }
#else
  let chip: OpaquePointer?

  /// What is on port d0 of this chip.
  public var d0: SimDevice { port(Sim.d0) }
  /// What is on port d1 of this chip.
  public var d1: SimDevice { port(Sim.d1) }
  /// What is on port d2 of this chip.
  public var d2: SimDevice { port(Sim.d2) }
  /// What is on port d3 of this chip.
  public var d3: SimDevice { port(Sim.d3) }
  /// What is on port d4 of this chip.
  public var d4: SimDevice { port(Sim.d4) }
  /// What is on port d5 of this chip.
  public var d5: SimDevice { port(Sim.d5) }
  /// The housing. Connect it to a port of another chip that reads from this one.
  public var db: SimDevice { port(Sim.db) }

  private func port(_ port: SimDevice) -> SimDevice {
    SimDevice(device: sim_port(chip, port.device))
  }
#endif
}

#if !IC10
/// Makes a chip and runs it, on the thread of that chip.
private final class ChipBody {
  let run: () -> Void
  init(_ run: @escaping () -> Void) { self.run = run }
}
#endif

/// The world around the chip, for runs without the game.
///
/// A program of one file describes the world in a function with the name
/// `ic10_simulation`, which runs before every tick:
///
///     enum World { static var room = 290.0 }
///
///     @_cdecl("ic10_simulation") func simulation() {
///       World.room += Sim.d1.on ? 0.5 : -0.2
///       Sim.d0.temperature = World.room
///     }
///
/// A project of several chips has a main.swift with ``chip(_:named:housing:)`` and
/// ``run(ticks:_:)`` instead. Its chips have ports of their own, so `Sim.d0` is only
/// for programs of one file. See guide/simulation.md.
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
  public static func chip<C: Chip>(
    _ type: C.Type, named name: StaticString? = nil, housing: StaticString? = nil
  ) -> SimChip { SimChip() }
  public static func run(ticks: Int, _ world: () -> Void = {}) {}
  public static func check(_ condition: Bool, _ message: StaticString = "check failed") {}
#else
  /// What is on port d0 of the chip.
  public static var d0: SimDevice { SimDevice(device: IC10Simulator.d0) }
  /// What is on port d1 of the chip.
  public static var d1: SimDevice { SimDevice(device: IC10Simulator.d1) }
  /// What is on port d2 of the chip.
  public static var d2: SimDevice { SimDevice(device: IC10Simulator.d2) }
  /// What is on port d3 of the chip.
  public static var d3: SimDevice { SimDevice(device: IC10Simulator.d3) }
  /// What is on port d4 of the chip.
  public static var d4: SimDevice { SimDevice(device: IC10Simulator.d4) }
  /// What is on port d5 of the chip.
  public static var d5: SimDevice { SimDevice(device: IC10Simulator.d5) }
  /// The housing of the chip.
  public static var db: SimDevice { SimDevice(device: IC10Simulator.db) }
  /// Complete ticks since the start.
  public static var ticks: Int { Int(sim_ticks()) }
  /// The same in seconds: a tick is 0.5 s.
  public static var time: Double { sim_time() }

  /// Puts one more device on the data network. Do it once:
  ///
  ///     if Sim.ticks == 0 { World.battery = Sim.add("StructureBattery") }
  ///
  /// Such a device is strict: the run stops when the program reads a value that
  /// nobody has set.
  ///
  /// - Parameters:
  ///   - prefab: The kind, such as `StructureBattery`.
  ///   - name: The label.
  public static func add(_ prefab: StaticString, name: StaticString? = nil) -> SimDevice {
    SimDevice(device: sim_add(text(prefab), name.map(text)))
  }
  /// Puts a device on a port. `nil` leaves the port empty.
  ///
  /// - Parameters:
  ///   - port: ``d0`` and so on, or a port of a ``SimChip``.
  ///   - device: From ``add(_:name:)``, or the housing of another chip:
  ///     ``SimChip/db``.
  public static func connect(_ port: SimDevice, _ device: SimDevice?) {
    sim_connect(port.device, device?.device)
  }

  /// Adds a chip to the simulation of a project, which is its main.swift:
  ///
  ///     let recipes = Sim.chip(Recipes.self)
  ///     let dosing = Sim.chip(Dosing.self, named: "Dosing 1")
  ///     Sim.connect(dosing.d5, recipes.db)
  ///     Sim.run(ticks: 400) {
  ///       dosing.d0.pressure = 100
  ///     }
  ///
  /// Add all chips before ``run(ticks:_:)``.
  ///
  /// - Parameters:
  ///   - type: The program of the chip.
  ///   - name: The label of its housing, by default the name of the type.
  ///   - housing: The kind of the housing, by default `StructureCircuitHousing`.
  public static func chip<C: Chip>(
    _ type: C.Type, named name: String? = nil, housing: StaticString? = nil
  ) -> SimChip {
    let body = ChipBody {
      var chip = C()
      chip.run()
    }
    let program = String(describing: type)
    return SimChip(
      chip: sim_start_chip(
        name ?? program, program, housing.map(text),
        { Unmanaged<ChipBody>.fromOpaque($0!).takeUnretainedValue().run() },
        Unmanaged.passRetained(body).toOpaque()))
  }
  /// Runs all chips of a project.
  ///
  /// - Parameters:
  ///   - ticks: The length of the run. The option `--ticks` replaces it.
  ///   - world: The world around the chips. It runs before every tick.
  public static func run(ticks: Int, _ world: () -> Void = {}) {
    for _ in 0..<sim_length(Int32(ticks)) {
      world()
      sim_tick()
    }
  }

  /// Stops the run with an error if the condition is false.
  ///
  ///     Sim.check(World.room < 310, "too hot")
  public static func check(
    _ condition: Bool, _ message: StaticString = "check failed",
    file: StaticString = #file, line: Int32 = #line
  ) {
    if !condition { sim_stop(text(file), line, text(message)) }
  }
#endif
}
