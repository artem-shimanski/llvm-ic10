# Swift

Programs in Swift use the module `IC10`. This guide tells what is different from Swift elsewhere.

```swift
import IC10

while true {
  yield()
  d1.on = d0.temperature < 293.15
}
```

## The compiler

```sh
python3 sdk/swiftc.py program.swift -o program.ic10
python3 sdk/sim.py program.swift
```

| To | You need |
|---|---|
| compile for the chip | `swiftc` from [swift.org](https://www.swift.org/install/), tested with 6.4.4 for Linux |
| run in the simulator | the same, or the compiler of Xcode, tested with Xcode 27.2 |

The compiler in Xcode cannot build for the chip, because it has no Embedded Swift for processors without an operating system. The script takes `swiftc` from `--swiftc`, `$SWIFTC` or `PATH`, and clang from this project or from `--clang`.

## What works

Structures, enumerations with and without values, `Optional`, tuples, generics, protocols, closures that do not outlive the function, constant arrays, `switch` with patterns.

What does not work needs a heap: classes, `String`, arrays that change. The compiler says `the program needs a heap`. For a short history use a tuple:

```swift
import IC10

var last = (0.0, 0.0, 0.0)

while true {
  yield()
  last = (last.1, last.2, d0.pressure)
  d1.setting = (last.0 + last.1 + last.2) / 3
}
```

## Numbers

- **`Int` has 32 bits on the chip** and 64 bits in the simulator. Write `Int32` where that matters.
- **An overflow stops the chip.** So do similar errors, such as `!` with `nil`. The chip then stays in a loop of `yield` and does nothing more. The checks take lines, and `--unchecked` removes them: do that only if you know that nothing overflows.
- **Use `Double` for most things.** Values of devices are `Double`, and it has no such checks.
- Mathematics: `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `exp`, `log` and `pow` are in the module, with angles in radians. `x.squareRoot()`, `x.rounded(.down)`, `abs(x)`, `min` and `max` are from the standard library. If no number there can be NaN, `--fast-minmax` of `swiftc.py` makes them shorter, see [Fitting into 128 lines](fitting.md#5-flags-of-the-compiler).
- Swift stores a `Double` inside an enumeration as an integer, and the target recognises such constants by their value. It can be wrong if a program keeps in enumerations both `Double` and integer constants above 860 million or below −1.2 billion.

## The simulated world

A function with the name `ic10_simulation` runs before every tick:

```swift
enum World { static var room = 290.0 }

@_cdecl("ic10_simulation")
func simulation() {
  World.room += Sim.d1.on ? 0.5 : -0.2
  Sim.d0.temperature = World.room
}
```

Keep its state in static properties. The variables of the program belong to the chip. More in [Simulation](simulation.md).

## Several chips

In a [project](several-chips.md) a chip is a structure with the protocol `Chip`. Its files are compiled in the mode of Swift 6, which reports variables outside of the chips as errors.
