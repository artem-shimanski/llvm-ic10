# llvm-ic10

An LLVM target that compiles C, C++ and Swift to the assembly of the programmable chips (IC10) in the game Stationeers. The output is the finished text of a program: paste it into the editor of the chip.

> [!NOTE]
> This is an unofficial fan project. It is not affiliated with or endorsed by RocketWerkz, the developer of Stationeers, or by the LLVM Project. The compiler is tested against an emulator, so expect differences from the game and check a program there before you rely on it.

```c
#include "ic10.h"

int main(void) {
  for (;;) {
    yield();
    store(d1, On, load(d0, Temperature) < 293.15);
  }
}
```

You can also [run a program without the game](#running-without-the-game) on virtual devices, under a debugger if you like. That needs neither LLVM nor a build of this project.

## Download

[Releases](../../releases) have packages for macOS (Apple silicon), Linux (x86-64 and ARM64, glibc 2.35 or later, such as Ubuntu 22.04) and Windows (x86-64). Unpack one and run the commands below in its folder:

```sh
bin/clang --target=ic10 -Os -S -I include examples/thermostat.c -o thermostat.ic10
```

- The packages have everything but Python 3, which the scripts in `sdk` need, and Swift, see [below](#swift).
- The programs are not signed. If macOS refuses to run the compiler, remove the mark of a download: `xattr -dr com.apple.quarantine .`
- On Windows only the compiler runs natively. The [simulator](#running-without-the-game) needs WSL and the package for Linux.

## Building

A build is needed only for changes to the compiler, or if there is no package for your system.


```sh
scripts/build.sh
```

You need `git`, `cmake`, `ninja`, Python 3 and a C++ compiler. The script downloads the sources of LLVM 23.1.8 (about 110 MB) into `build/llvm-project`, applies [a small patch](patches/llvm.patch), adds the target and builds `clang` and `llc` in `build/out`. This is a build of a whole compiler: the first one takes from tens of minutes to a few hours, depending on the machine. Later runs compile only what has changed, and `ccache` is used if it is installed.

If you have a clone of LLVM already, the script can take the sources from it:

```sh
scripts/build.sh /path/to/llvm-project
```

The clone has to contain the tag `llvmorg-23.1.8`. Its working tree stays as it is, it only gets a record of the new worktree in `build/llvm-project`.

The target in `build/llvm-project` is a link to this repository, so after a change just run the script again.

## Usage

```sh
bin/clang --target=ic10 -Os -S -I include examples/thermostat.c -o thermostat.ic10
```

If you have built the compiler yourself, it is `build/out/bin/clang`, here and below.

- Devices are available through the macros in [include/ic10.h](include/ic10.h). Names such as `d0`, `Temperature` and `Average` get into the program as written, so a new `LogicType` works without changes to the compiler.
- `-Os` usually gives the shortest program. If your calculations never produce NaN, `-ffinite-math-only` removes extra lines from comparisons.
- A program has to be one file, because there is no linker. Use `#include` for other files.
- The compiler warns if the program does not fit into the limits of the chip: 128 lines, 4096 bytes, 90 characters in a line, 512 stack cells.

## Swift

```sh
python3 sdk/swiftc.py examples/swift/thermostat.swift -o thermostat.ic10
```

```swift
import IC10

while true {
  yield()
  d1.on = d0.temperature < 293.15
}
```

This takes the clang from this project (`--clang`, by default the one of the package or of your build) and an ordinary Swift compiler from [swift.org](https://www.swift.org/install/) (`--swiftc`, `$SWIFTC` or `PATH`). Tested with Swift 6.4.4 for Linux. The compiler in Xcode cannot build for the chip, since it has no Embedded Swift for processors without an operating system. It is enough for the simulator: tested with Xcode 27.2 (Swift 6.4.2).

- Devices: `d0.temperature`, `d0.slot(1).quantity`, `Devices("StructureSolarPanel").load(.charge, .sum)`, `RemoteDevice(id:)`. Everything is in [sdk/swift/IC10.swift](sdk/swift/IC10.swift).
- Switches (`on`, `open`, `lock`) are of type `Bool`; `d0[.on]` is their number. Write a name that is not in [the list](sdk/swift/Names.swift) as a string: `d0["NewName"]`. The compiler does not notice a misspelled string.
- A name has to be known at compile time. To choose a property at run time, use its number: `d0[number: 6]`, see [the numbers](#numbers-of-logic-types).
- Structures, enumerations, `Optional`, generics, protocols and constant arrays work. Classes, strings and mutable arrays do not: they need a heap.
- An overflow of `Int` and similar errors stop the chip: it stays in a loop of `yield`. These checks take 1 to 4 lines each, and `--unchecked` removes them.
- `Int` has 32 bits on the chip and 64 bits in the simulator. Write `Int32` where that matters.
- Swift stores a `Double` inside an enumeration as an integer, and the target recognises such constants by their value. It can be wrong if a program keeps in enumerations both `Double` and integer constants above 860 million or below −1.2 billion.

A function with a fixed name describes the world for the simulator, see [sdk/swift/Simulation.swift](sdk/swift/Simulation.swift) and [the example](examples/swift/thermostat.swift). Run it in the same way: `python3 sdk/sim.py examples/swift/thermostat.swift`.

For other languages without C macros, [include/ic10_functions.h](include/ic10_functions.h) declares the same operations as functions: a call of `__ic10_load(0, "Temperature")` becomes the single instruction `l r0 d0 Temperature`.

## Running without the game

An ordinary compiler can build the same program for x86 or ARM and run it on virtual devices, also under a debugger. You do not need LLVM for that, only `cc` and Python 3.

```sh
python3 sdk/sim.py examples/thermostat.c
```

The program runs as it is: devices are already connected to `d0`–`d5` and `db`, values that nobody has set are 0, and the console shows the changes that the program makes.

```
  tick 2 (1.0 s): d1 On = 1, d2 On = 0
  tick 42 (21.0 s): d1 On = 0
```

To make the values change, describe the world around the chip in the same file:

```c
#include "ic10.h"

SIMULATION {
  static double room = 280;
  room += sim_get(d1, On) ? 0.5 : -0.2;
  sim_set(d0, Temperature, room);
}

int main(void) {
  for (;;) {
    yield();
    store(d1, On, load(d0, Temperature) < 293.15);
  }
}
```

The `SIMULATION` block runs before every tick. It disappears in a build for IC10, so there is no need to remove it. All functions are described in [include/ic10_sim.h](include/ic10_sim.h): `sim_print` prints to the console, `SIM_CHECK` stops the run with an error, `sim_add` adds devices for batch instructions.

| Option | Effect |
|---|---|
| `--ticks 1000` | length of the run, 200 ticks (100 s) by default |
| `--chip program.ic10` | after the native run, repeat it with a compiled program in the emulator of the chip |
| `--clang bin/clang` | the same, but compile the program for IC10 first |
| `--trace` | print every write, not only changes |
| `--scenarios file.sim.c` | instead of the block, run several cases from a separate file, for example [tests/sdk/thermostat.sim.c](tests/sdk/thermostat.sim.c) |

- Debugger: `lldb build/sim/thermostat`, with breakpoints right in `thermostat.c`.
- Set up the world in `SIMULATION` and not in `main()`. When a compiled `.ic10` is checked, the emulator runs the code of `main()`, and the `sim_` calls are no longer there.
- The code of the block has to compile for IC10 too. Put standard headers and what depends on them into `#ifndef __ic10__`, before `ic10.h`, which defines the macros `sleep` and `random`.
- A native run does not check the limits of the chip or find bugs of the compiler, and `float` has single precision there. Use `--chip` or `--clang` before you take a program to the game.
- `sleep` is rounded up to whole ticks. How exactly the game does it has not been checked.
- `ic10_line` (in a native run) and the network channels `db:0` are not supported.

## Running from Xcode

The same programs run in the simulator right from Xcode, with breakpoints, variables and completion. You need neither the IC10 compiler nor a separate Swift for that. Tested with Xcode 27.2 (Swift 6.4.2).

1. Open the folder of the repository: File → Open or `open -a Xcode Package.swift`.
2. Next to the Run button choose the scheme of a program, such as `thermostat` or `thermostat-swift`, and the device **My Mac**. Xcode may choose a connected iPhone by itself, and a program does not run there.
3. Press Run. The log of ticks appears in the console.

To add a program, put the file into `examples` or another folder of the repository and add a line to the list `programs` in [Package.swift](Package.swift). The scheme appears by itself and has the name of the file, with `-swift` at the end for Swift. Without the line Xcode does not see a new file.

- Set `--ticks 1000` and `--trace` in Product → Scheme → Edit Scheme → Run → Arguments. `--chip` works there too, but needs the full path of the `.ic10` file.
- The program runs in a thread of its own and `SIMULATION` in the main one. While the program is stopped, virtual time stands still.
- `swift run thermostat --ticks 1000` does the same without Xcode.
- Xcode does not make the `.ic10` file. For the chip, compile the program in a terminal: `clang --target=ic10` or `sdk/swiftc.py`.

## How it works

- A register holds a `double`. An `int` lives in it as its signed value, so one instruction adds numbers of either type. Code that wraps a result to 32 bits (3 more lines) appears only where an overflow is possible and defined: often for `unsigned`, rarely for `int`.
- Memory is the stack of the chip. An address is the number of a cell, and every value lives in the cell of its first byte.
- `r0`–`r7` pass arguments and results, `r8`–`r15` are preserved by calls, `ra` holds the line to return to, `sp` the top of the call stack.
- The stack of the chip holds the frame of `main`, then global variables, then the call stack.
- After `return` from `main` the chip stays in a loop of `yield`.

## Limitations

- Memory is used by `sizeof`: a `double` takes 8 addresses and an `int` 4, so there is room for about 64 `double` or 128 `int`. Small types (`char`, `short`) save space in arrays.
- `float` is calculated with the precision of `double`.
- Memory cannot be read as another type, and the bits of a `double` are not available (`memcpy` or a `union` with `long long`). The compiler reports an error where it notices this.
- `memset` with a value other than zero is right only for arrays of `char`.
- There is no `memmove`, `printf`, `malloc`, exceptions, constructors of global objects, functions with a variable number of arguments, arrays of variable length, or functions that need more than 8 registers for arguments (`long long` takes two).
- Arrays are read with `get r db addr`. This works when the chip sits in an ordinary housing, but not in a slot of another machine, such as an air conditioner.
- Compile with `-S`: IC10 has no object files.

## Numbers of logic types

They are needed only when a program chooses the type at run time: `d0[number: 6]` in Swift, `__ic10_load_type(0, 6)` in C. Everywhere else use the name, which is more reliable. The game has more types than this list.

| # | Name | # | Name | # | Name | # | Name |
|---:|---|---:|---|---:|---|---:|---|
| 1 | `Power` | 2 | `Open` | 3 | `Mode` | 4 | `Error` |
| 5 | `Pressure` | 6 | `Temperature` | 7 | `PressureExternal` | 8 | `PressureInternal` |
| 9 | `Activate` | 10 | `Lock` | 11 | `Charge` | 12 | `Setting` |
| 13 | `Reagents` | 14 | `RatioOxygen` | 15 | `RatioCarbonDioxide` | 16 | `RatioNitrogen` |
| 17 | `RatioPollutant` | 18 | `RatioVolatiles` | 19 | `RatioWater` | 20 | `Horizontal` |
| 21 | `Vertical` | 22 | `SolarAngle` | 23 | `Maximum` | 24 | `Ratio` |
| 25 | `PowerPotential` | 26 | `PowerActual` | 27 | `Quantity` | 28 | `On` |
| 33 | `RequiredPower` | 34 | `HorizontalRatio` | 35 | `VerticalRatio` | 36 | `PowerRequired` |
| 37 | `Idle` | 38 | `Color` | 41 | `RecipeHash` | 61 | `CompletionRatio` |
| 62 | `ClearMemory` | 63 | `ExportCount` | 64 | `ImportCount` | 65 | `PowerGeneration` |
| 66 | `TotalMoles` | 67 | `Volume` | 68 | `Plant` | 69 | `Harvest` |
| 70 | `Output` | 71 | `PressureSetting` | 72 | `TemperatureSetting` | 73 | `TemperatureExternal` |
| 74 | `Filtration` | 75 | `AirRelease` | 76 | `PositionX` | 77 | `PositionY` |
| 78 | `PositionZ` | 79 | `VelocityMagnitude` | 84 | `PrefabHash` | 165 | `Channel0` |
| 166 | `Channel1` | 167 | `Channel2` | 168 | `Channel3` | 169 | `Channel4` |
| 170 | `Channel5` | 171 | `Channel6` | 172 | `Channel7` | 173 | `LineNumber` |
| 217 | `ReferenceId` | 268 | `NameHash` | | | | |

## Directories

| Path | Contents |
|---|---|
| `llvm/lib/Target/IC10` | the target |
| `clang/lib` | the description of the target for clang |
| `patches/llvm.patch` | changes to existing files of LLVM and clang |
| `scripts/build.sh` | downloads LLVM and builds the compiler |
| `scripts/package.py` | makes a release package from a build |
| `include/ic10.h` | access to devices |
| `include/ic10_functions.h` | the same as plain functions, for Swift and other languages |
| `include/ic10_native.h`, `include/ic10_sim.h` | the same macros for x86 and ARM, functions of the simulation |
| `sdk` | virtual devices and running without the game |
| `sdk/swift`, `sdk/swiftc.py` | the module `IC10` for Swift and compiling Swift for the chip |
| `skills/ic10` | a skill that teaches AI agents to write programs with this compiler |
| `Package.swift` | running programs from Xcode |
| `examples` | examples |
| `tests` | an emulator of IC10 and tests that compare the chip with a native run |

## Tests

```sh
python3 tests/sdk.py                                  # the simulator, no LLVM needed
python3 tests/sdk.py --clang build/out/bin/clang      # the same with freshly compiled programs
python3 tests/run.py --clang build/out/bin/clang      # the compiler
```

Tests of Swift run if there is a `swiftc`. GitHub Actions runs all of this for every pull request, see [.github/workflows/tests.yml](.github/workflows/tests.yml).

## Releases

A tag such as `v0.1.0` starts [.github/workflows/release.yml](.github/workflows/release.yml). It builds the packages for all systems, tests them and puts them into a draft of a release, which you then check and publish on GitHub. Started by hand, it only builds the packages.

## License

[Apache License 2.0 with LLVM Exceptions](LICENSE), the license of LLVM itself. Copyright 2026 the llvm-ic10 authors.

- The target and the patch are based on code of the LLVM Project, which has the same license.
- The release packages contain Clang. Its license and the notices of the code from others in it are in `LICENSES-CLANG.txt` there.
- The license does not extend to the programs that you compile. They are yours.

## Sources

The knowledge of how the chip works comes from these projects, with thanks to their authors:

- the [Stationeers wiki](https://stationeers-wiki.com), also for the idea of `examples/solar.c`,
- [ic10emu](https://github.com/Ryex/ic10emu) and [stationeers-compiler](https://github.com/AelitaStyles/stationeers-compiler), for how bit operations behave,
- [ic10go](https://github.com/peterxm/ic10go), for checks made in the game,
- the [IC10 cheatsheet](https://simpauljack.com/tools/ic10-cheatsheet/), for the numbers of logic types.
