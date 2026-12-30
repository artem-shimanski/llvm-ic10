// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Devices for programs in Swift, on the chip and in the simulator.
//
//     import IC10
//
//     while true {
//       yield()
//       d1.on = d0.temperature < 293.15
//     }
//
// Every access is one instruction on the chip. The names are in Names.swift.

import IC10Functions

// The strings become a part of the instruction, so they have to reach the
// compiler as literals: everything that hands them on is transparent.
@usableFromInline @_transparent
func text(_ literal: StaticString) -> UnsafePointer<CChar> {
  UnsafeRawPointer(literal.utf8Start).assumingMemoryBound(to: CChar.self)
}

/// The name of a value of a device, such as ``temperature``.
///
/// A string literal works as well, for names that are not in the list:
///
///     let level = d0["NewName"]
///
/// The name becomes a part of the instruction, so it has to be known at compile
/// time. Nothing checks it before the program runs: a misspelled name stops the
/// chip in the game.
public struct LogicType: ExpressibleByStringLiteral {
  /// The name as the game writes it, such as `Temperature`.
  public let name: StaticString
  /// Makes a name from a string literal: `let type: LogicType = "On"`.
  @_transparent public init(stringLiteral name: StaticString) { self.name = name }
}

/// The name of a value of a slot, such as ``quantity``. A string literal works as
/// well, see ``LogicType``.
public struct SlotType: ExpressibleByStringLiteral {
  /// The name as the game writes it, such as `Temperature`.
  public let name: StaticString
  /// Makes a name from a string literal: `let type: SlotType = "On"`.
  @_transparent public init(stringLiteral name: StaticString) { self.name = name }
}

/// How to make one number of the values of many devices.
public struct BatchMode {
  /// The name as the game writes it, such as `Average`.
  public let name: StaticString
  @usableFromInline @_transparent init(_ name: StaticString) { self.name = name }
  /// The mean. NaN if there are no devices.
  public static var average: BatchMode { @_transparent get { BatchMode("Average") } }
  /// The sum. 0 if there are no devices.
  public static var sum: BatchMode { @_transparent get { BatchMode("Sum") } }
  /// The smallest value. 0 if there are no devices.
  public static var minimum: BatchMode { @_transparent get { BatchMode("Minimum") } }
  /// The largest value. Minus infinity if there are no devices.
  public static var maximum: BatchMode { @_transparent get { BatchMode("Maximum") } }
  /// The number of devices. With a label it still counts all devices of the kind: a
  /// bug of the game that the simulator repeats.
  public static var count: BatchMode { @_transparent get { BatchMode("Count") } }
}

/// Something with values: ``Device``, ``RemoteDevice`` and ``SimDevice``.
///
/// The properties, such as ``temperature`` and ``on``, are in Names.swift. Every
/// access of one is an instruction of its own, so keep a value that is needed twice
/// in a variable.
public protocol LogicValues {
  /// A value by its name. Switches are 0 or 1 here: `d0[.on]`.
  subscript(type: LogicType) -> Double { get nonmutating set }
}

/// Something with values of a slot: ``Slot`` and ``SimSlot``. The properties, such as
/// ``quantity``, are in Names.swift.
public protocol SlotValues {
  /// A value of the slot by its name.
  subscript(type: SlotType) -> Double { get nonmutating set }
}

// MARK: - Devices on ports or with a name

/// The port of a device that is chosen by its name. The compiler knows it.
@usableFromInline var namedPort: Int32 { @_transparent get { -2 } }

/// One device: on a port of the chip or with a label.
///
///     d1.on = d0.temperature < 293.15
///
/// Reading or writing a port with nothing on it stops the chip, and so does a value
/// that the device does not have. Ask ``isConnected`` first if a device is
/// optional.
public struct Device: LogicValues {
  /// 0...5 for `d0`...`d5`, −1 for `db`, −2 for a device with a label.
  public let port: Int32
  @usableFromInline let prefab: Double
  @usableFromInline let name: Double

  /// The device on a port.
  ///
  ///     for i in 0..<3 { Device(port: i).on = true }
  ///
  /// - Parameter port: 0...5 for `d0`...`d5`. The number may be computed at run
  ///   time.
  @_transparent public init(port: Int) {
    self.port = Int32(truncatingIfNeeded: port)
    prefab = 0
    name = 0
  }

  /// A device anywhere on the network by its kind and the name that the Labeller
  /// gave it. It takes no port. Its slots and `subscript(number:)` are not
  /// available.
  ///
  ///     let pump = Device("StructureVolumePump", named: "Hot Pump")
  ///     pump.on = pump.setting > 0
  ///
  /// If there is no such device, values are NaN and nothing is written. If there
  /// are several, values are their average and all of them are written.
  ///
  /// - Parameters:
  ///   - prefab: The kind as the Stationpedia writes it, such as
  ///     `StructureVolumePump`.
  ///   - name: The label. Only ASCII characters, and no quotation marks.
  @_transparent public init(_ prefab: StaticString, named name: StaticString) {
    port = namedPort
    self.prefab = hash(prefab)
    self.name = hash(name)
  }

  /// A value by its name. Use it for names that are not in the list and for the
  /// number of a switch: `d0["NewName"]`, `d0[.on]`.
  public subscript(type: LogicType) -> Double {
    @_transparent get {
      port == namedPort
        ? __ic10_load_batch_named(prefab, name, text(type.name), text("Average"))
        : __ic10_load(port, text(type.name))
    }
    @_transparent nonmutating set {
      if port == namedPort {
        __ic10_store_batch_named(prefab, name, text(type.name), newValue)
      } else {
        __ic10_store(port, text(type.name), newValue)
      }
    }
  }

  /// A value by the number of its logic type, for a choice at run time. The numbers
  /// are in guide/devices.md. Not for a device with a label.
  ///
  ///     let value = d0[number: Int(d1.setting)]
  public subscript(number type: Int) -> Double {
    @_transparent get { __ic10_load_type(port, Int32(truncatingIfNeeded: type)) }
    @_transparent nonmutating set {
      __ic10_store_type(port, Int32(truncatingIfNeeded: type), newValue)
    }
  }

  /// Whether something is on the port, or some device has the name.
  public var isConnected: Bool {
    @_transparent get {
      port == namedPort ? foundId > 0 : __ic10_is_connected(port) != 0
    }
  }

  /// The ReferenceId of a device with a name, below 0 if there is none.
  @usableFromInline var foundId: Double {
    @_transparent get {
      __ic10_load_batch_named(prefab, name, text("ReferenceId"), text("Maximum"))
    }
  }

  /// A slot of the device. Slots are counted from 0. Not for a device with a label.
  ///
  ///     let ore = d0.slot(0).quantity
  @_transparent public func slot(_ index: Int) -> Slot {
    Slot(port: port, index: Int32(truncatingIfNeeded: index))
  }
}

/// A slot of a device on a port, from ``Device/slot(_:)``.
public struct Slot: SlotValues {
  /// The port of the device, see ``Device/port``.
  public let port: Int32
  /// The number of the slot, from 0.
  public let index: Int32
  @usableFromInline @_transparent init(port: Int32, index: Int32) {
    self.port = port
    self.index = index
  }

  /// A value of the slot by its name: `d0.slot(1)["NewName"]`.
  public subscript(type: SlotType) -> Double {
    @_transparent get { __ic10_load_slot(port, index, text(type.name)) }
    @_transparent nonmutating set {
      __ic10_store_slot(port, index, text(type.name), newValue)
    }
  }
}

/// The device on port d0.
public var d0: Device { @_transparent get { Device(port: 0) } }
/// The device on port d1.
public var d1: Device { @_transparent get { Device(port: 1) } }
/// The device on port d2.
public var d2: Device { @_transparent get { Device(port: 2) } }
/// The device on port d3.
public var d3: Device { @_transparent get { Device(port: 3) } }
/// The device on port d4.
public var d4: Device { @_transparent get { Device(port: 4) } }
/// The device on port d5.
public var d5: Device { @_transparent get { Device(port: 5) } }
/// The housing of the chip itself. Its `setting` is a free place to show a number.
public var db: Device { @_transparent get { Device(port: -1) } }

// MARK: - Other devices on the network

/// A device by its ReferenceId, the number that is different for every device.
///
///     let door = RemoteDevice(id: d0.referenceId)
///     door.open = true
public struct RemoteDevice: LogicValues {
  /// The ReferenceId.
  public let id: Double
  /// The device with this ReferenceId. If there is none, access stops the chip.
  @_transparent public init(id: Double) { self.id = id }

  /// A value by its name.
  public subscript(type: LogicType) -> Double {
    @_transparent get { __ic10_load_id(id, text(type.name)) }
    @_transparent nonmutating set { __ic10_store_id(id, text(type.name), newValue) }
  }
}

/// All devices of a kind on the network. One instruction reads or writes all of
/// them.
///
///     let panels = Devices("StructureSolarPanel")
///     let charge = panels.load(.charge, .sum)
///     panels.store(.vertical, 90)
public struct Devices {
  /// The hash of the kind.
  public let prefab: Double
  /// - Parameter prefab: The kind as the Stationpedia writes it, such as
  ///   `StructureSolarPanel`.
  @_transparent public init(_ prefab: StaticString) { self.prefab = hash(prefab) }
  /// For a hash that is known only at run time, such as `d2.prefabHash`: then any
  /// device of the kind on `d2` tells the program which kind that is.
  @_transparent public init(prefabHash: Double) { prefab = prefabHash }

  /// One number of a value of all devices. ``BatchMode`` tells what it is if there
  /// are no devices.
  @_transparent public func load(_ type: LogicType, _ mode: BatchMode) -> Double {
    __ic10_load_batch(prefab, text(type.name), text(mode.name))
  }
  /// Writes a value to all devices. A switch takes 0 or 1.
  @_transparent public func store(_ type: LogicType, _ value: Double) {
    __ic10_store_batch(prefab, text(type.name), value)
  }
  /// One number of a value of the same slot of all devices.
  @_transparent
  public func load(slot: Int, _ type: SlotType, _ mode: BatchMode) -> Double {
    __ic10_load_batch_slot(
      prefab, Int32(truncatingIfNeeded: slot), text(type.name), text(mode.name))
  }
  /// Those with a label: `Devices("StructureBattery").named("Main")`.
  @_transparent public func named(_ name: StaticString) -> NamedDevices {
    NamedDevices(prefab: prefab, name: hash(name))
  }
}

/// All devices of a kind with the same label, from ``Devices/named(_:)``. For a single
/// device ``Device/init(_:named:)`` is shorter to use.
public struct NamedDevices {
  /// The hash of the kind.
  public let prefab: Double
  /// The hash of the label.
  public let name: Double
  @usableFromInline @_transparent init(prefab: Double, name: Double) {
    self.prefab = prefab
    self.name = name
  }

  /// One number of a value of these devices. ``BatchMode/count`` ignores the label.
  @_transparent public func load(_ type: LogicType, _ mode: BatchMode) -> Double {
    __ic10_load_batch_named(prefab, name, text(type.name), text(mode.name))
  }
  /// Writes a value to all of these devices.
  @_transparent public func store(_ type: LogicType, _ value: Double) {
    __ic10_store_batch_named(prefab, name, text(type.name), value)
  }
}

/// The number that the game uses for a name, `HASH("text")` in IC10. Compare it
/// with `occupantHash`, `recipeHash` and the like.
///
///     let isIron = d0.slot(0).occupantHash == hash("ItemIronOre")
@_transparent public func hash(_ literal: StaticString) -> Double {
  __ic10_hash(text(literal))
}

// MARK: - Time

/// Waits for the next tick, half a second later. Put it into every endless loop: a
/// program that never yields is suspended after 128 lines per tick, wherever it is.
@_transparent public func yield() { __ic10_yield() }
/// Waits for some seconds. The program does nothing in this time, so do not use it
/// where something has to be watched. The simulator rounds up to whole ticks.
@_transparent public func sleep(_ seconds: Double) { __ic10_sleep(seconds) }
/// A random number in 0..<1. The simulator gives the same numbers in every run.
@_transparent public func random() -> Double { __ic10_random() }
