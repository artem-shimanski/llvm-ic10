// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Several chips that work together. A folder with such files is a project:
//
//     struct Recipes: Chip {
//       struct Output { var temperature, pressure: Double }
//
//       mutating func run() {
//         while true {
//           yield()
//           publish(Output(temperature: 750, pressure: 23_600))
//         }
//       }
//     }
//
//     struct Dosing: Chip {
//       let recipes = Link<Recipes>(d5)  // the housing of the other chip
//       var isVenting = false            // the memory of this one
//
//       mutating func run() {
//         while true {
//           yield()
//           guard let target = recipes.output else { continue }
//           d1.on = d0.temperature < target.temperature
//         }
//       }
//     }
//
// sdk/build.py makes a program for every chip of the folder. Its main.swift is
// the simulation of all of them, see Sim.chip in Simulation.swift.

import IC10Functions

/// The program of one chip of a project. Its properties are its memory.
///
///     struct Counter: Chip {
///       var ticks = 0
///
///       mutating func run() {
///         while true {
///           yield()
///           ticks += 1
///           db.setting = Double(ticks)
///         }
///       }
///     }
///
/// sdk/build.py makes a program of every such structure in the folder of the
/// project. See guide/several-chips.md.
public protocol Chip {
  /// What other chips can read. Numbers, `Bool`, enumerations without values and
  /// structures of them; no optionals and no enumerations with values. A chip that
  /// publishes nothing leaves it out.
  associatedtype Output: BitwiseCopyable = NoOutput
  /// Every property needs an initial value: the chip starts with them.
  init()
  /// Never returns: a chip waits for the next tick in a loop.
  mutating func run()
}

/// The ``Chip/Output`` of a chip that publishes nothing.
public struct NoOutput: BitwiseCopyable {}

extension Chip {
  /// Makes a value readable for other chips, all of it at once. It replaces the
  /// previous one.
  ///
  /// Every call takes lines of its own, about two and one for each field, so call it
  /// in one place of the loop.
  @inlinable @inline(__always) public func publish(_ output: Output) {
    var copy = output
    __ic10_publish(&copy, Int32(MemoryLayout<Output>.size), typeText(Output.self))
  }
}

/// Another chip, to read what it publishes.
///
///     let recipes = Link<Recipes>(d5)
///
///     guard let target = recipes.output else { continue }
///
/// Both programs have to be compiled from the same declaration of
/// ``Chip/Output``. Reading has been tested in the emulator only, not in the game.
public struct Link<Source: Chip> {
  @usableFromInline let housing: Device

  /// By the port that its housing is on. A device without a chip on this port stops
  /// the program.
  @_transparent public init(_ port: Device) { housing = port }

  /// By the name that the Labeller gave its housing, anywhere on the network. The
  /// housing has to be an ordinary one, `StructureCircuitHousing`.
  @_transparent public init(named name: StaticString) {
    housing = Device("StructureCircuitHousing", named: name)
  }
  /// The same for another kind of housing, such as
  /// `StructureCircuitHousingCompact`.
  @_transparent public init(named name: StaticString, housing: StaticString) {
    self.housing = Device(housing, named: name)
  }

  /// What the chip has published last. `nil` if there is no chip, if it has not
  /// published anything yet, or if it has published a value of another type.
  ///
  /// A chip without power or with an error keeps its last value. Within a tick
  /// the value is from this tick or from the one before.
  ///
  /// Every use reads again. Keep the value in a constant to read it once; only the
  /// fields that the program uses take lines.
  @inlinable public var output: Source.Output? {
    @inline(__always) get {
      let size = Int32(MemoryLayout<Source.Output>.size)
      let type = typeText(Source.Output.self)
      // There is no way to declare a variable without a value. The optimizer
      // drops the reads from this address: nobody looks at them.
      #if IC10
      var value = UnsafePointer<Source.Output>(bitPattern: 8).unsafelyUnwrapped.pointee
      #else
      let place = UnsafeMutablePointer<Source.Output>.allocate(capacity: 1)
      defer { place.deallocate() }
      UnsafeMutableRawPointer(place).initializeMemory(
        as: UInt8.self, repeating: 0, count: MemoryLayout<Source.Output>.size)
      var value = place.pointee
      #endif
      let isFound =
        housing.port == namedPort
        ? __ic10_fetch_id(housing.foundId, &value, size, type)
        : __ic10_fetch(housing.port, &value, size, type)
      return isFound != 0 ? value : nil
    }
  }
}

/// The compiler for the chip tells types apart by itself.
@inlinable @inline(__always)
func typeText<T>(_ type: T.Type) -> UnsafePointer<CChar> {
  #if IC10
  text("")
  #else
  nativeTypeText(type)
  #endif
}

#if !IC10
/// Chips never run at the same time, so this needs no lock.
private var typeTexts: [ObjectIdentifier: UnsafePointer<CChar>] = [:]

@usableFromInline func nativeTypeText<T>(_ type: T.Type) -> UnsafePointer<CChar> {
  if let known = typeTexts[ObjectIdentifier(type)] { return known }
  let name = Array(String(reflecting: type).utf8CString)
  let copy = UnsafeMutablePointer<CChar>.allocate(capacity: name.count)
  copy.initialize(from: name, count: name.count)
  typeTexts[ObjectIdentifier(type)] = UnsafePointer(copy)
  return UnsafePointer(copy)
}
#endif
