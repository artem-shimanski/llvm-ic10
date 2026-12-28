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

/// The name of a value of a device. A string literal works as well.
public struct LogicType: ExpressibleByStringLiteral {
  public let name: StaticString
  @_transparent public init(stringLiteral name: StaticString) { self.name = name }
}

/// The name of a value of a slot.
public struct SlotType: ExpressibleByStringLiteral {
  public let name: StaticString
  @_transparent public init(stringLiteral name: StaticString) { self.name = name }
}

/// What to do with the values of many devices.
public struct BatchMode {
  public let name: StaticString
  @usableFromInline @_transparent init(_ name: StaticString) { self.name = name }
  public static var average: BatchMode { @_transparent get { BatchMode("Average") } }
  public static var sum: BatchMode { @_transparent get { BatchMode("Sum") } }
  public static var minimum: BatchMode { @_transparent get { BatchMode("Minimum") } }
  public static var maximum: BatchMode { @_transparent get { BatchMode("Maximum") } }
  public static var count: BatchMode { @_transparent get { BatchMode("Count") } }
}

public protocol LogicValues {
  subscript(type: LogicType) -> Double { get nonmutating set }
}

public protocol SlotValues {
  subscript(type: SlotType) -> Double { get nonmutating set }
}

// MARK: - Devices on ports

public struct Device: LogicValues {
  public let port: Int32

  /// 0...5 for d0...d5. The number may be computed at run time.
  @_transparent public init(port: Int) { self.port = Int32(truncatingIfNeeded: port) }

  public subscript(type: LogicType) -> Double {
    @_transparent get { __ic10_load(port, text(type.name)) }
    @_transparent nonmutating set { __ic10_store(port, text(type.name), newValue) }
  }

  /// A logic type by its number, for a choice at run time.
  public subscript(number type: Int) -> Double {
    @_transparent get { __ic10_load_type(port, Int32(truncatingIfNeeded: type)) }
    @_transparent nonmutating set {
      __ic10_store_type(port, Int32(truncatingIfNeeded: type), newValue)
    }
  }

  public var isConnected: Bool { @_transparent get { __ic10_is_connected(port) != 0 } }

  @_transparent public func slot(_ index: Int) -> Slot {
    Slot(port: port, index: Int32(truncatingIfNeeded: index))
  }
}

public struct Slot: SlotValues {
  public let port: Int32
  public let index: Int32
  @usableFromInline @_transparent init(port: Int32, index: Int32) {
    self.port = port
    self.index = index
  }

  public subscript(type: SlotType) -> Double {
    @_transparent get { __ic10_load_slot(port, index, text(type.name)) }
    @_transparent nonmutating set {
      __ic10_store_slot(port, index, text(type.name), newValue)
    }
  }
}

public var d0: Device { @_transparent get { Device(port: 0) } }
public var d1: Device { @_transparent get { Device(port: 1) } }
public var d2: Device { @_transparent get { Device(port: 2) } }
public var d3: Device { @_transparent get { Device(port: 3) } }
public var d4: Device { @_transparent get { Device(port: 4) } }
public var d5: Device { @_transparent get { Device(port: 5) } }
/// The housing of the chip.
public var db: Device { @_transparent get { Device(port: -1) } }

// MARK: - Other devices on the network

/// A device by its ReferenceId.
public struct RemoteDevice: LogicValues {
  public let id: Double
  @_transparent public init(id: Double) { self.id = id }

  public subscript(type: LogicType) -> Double {
    @_transparent get { __ic10_load_id(id, text(type.name)) }
    @_transparent nonmutating set { __ic10_store_id(id, text(type.name), newValue) }
  }
}

/// All devices of a kind:
///
///     let panels = Devices("StructureSolarPanel")
///     let charge = panels.load(.charge, .sum)
///     panels.store(.vertical, 90)
public struct Devices {
  public let prefab: Double
  @_transparent public init(_ prefab: StaticString) { self.prefab = hash(prefab) }
  /// For a hash that is known only at run time, such as d2.prefabHash.
  @_transparent public init(prefabHash: Double) { prefab = prefabHash }

  @_transparent public func load(_ type: LogicType, _ mode: BatchMode) -> Double {
    __ic10_load_batch(prefab, text(type.name), text(mode.name))
  }
  @_transparent public func store(_ type: LogicType, _ value: Double) {
    __ic10_store_batch(prefab, text(type.name), value)
  }
  @_transparent
  public func load(slot: Int, _ type: SlotType, _ mode: BatchMode) -> Double {
    __ic10_load_batch_slot(
      prefab, Int32(truncatingIfNeeded: slot), text(type.name), text(mode.name))
  }
  /// Those with a label.
  @_transparent public func named(_ name: StaticString) -> NamedDevices {
    NamedDevices(prefab: prefab, name: hash(name))
  }
}

public struct NamedDevices {
  public let prefab: Double
  public let name: Double
  @usableFromInline @_transparent init(prefab: Double, name: Double) {
    self.prefab = prefab
    self.name = name
  }

  @_transparent public func load(_ type: LogicType, _ mode: BatchMode) -> Double {
    __ic10_load_batch_named(prefab, name, text(type.name), text(mode.name))
  }
  @_transparent public func store(_ type: LogicType, _ value: Double) {
    __ic10_store_batch_named(prefab, name, text(type.name), value)
  }
}

/// HASH("text"), to compare with occupantHash and the like.
@_transparent public func hash(_ literal: StaticString) -> Double {
  __ic10_hash(text(literal))
}

// MARK: - Time

/// Waits for the next tick. A program that never yields is suspended after 128
/// lines per tick.
@_transparent public func yield() { __ic10_yield() }
@_transparent public func sleep(_ seconds: Double) { __ic10_sleep(seconds) }
/// A number in 0..<1.
@_transparent public func random() -> Double { __ic10_random() }
