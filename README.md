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

## Guides

- [Getting started](guide/getting-started.md): from a source file to a working chip
- [Devices](guide/devices.md): ports, labels, slots, many devices at once, names of values
- [Simulation](guide/simulation.md): the world around the chip, checks, the debugger, Xcode
- [Several chips](guide/several-chips.md): projects in which chips read values from each other
- [Fitting into 128 lines](guide/fitting.md): what takes lines and how to get rid of them
- [A project of your own](guide/own-project.md): the package for Xcode and VS Code, headers and tasks for C and C++
- [Swift](guide/swift.md): what works on the chip and what does not

## Download

[Releases](../../releases) have packages for macOS (Apple silicon), Linux (x86-64, glibc 2.35 or later, such as Ubuntu 22.04) and Windows (x86-64). Unpack one and run the commands below in its folder:

```sh
bin/clang --target=ic10 -Os -S -I include examples/thermostat.c -o thermostat.ic10
```

- The packages have everything but Python 3, which the scripts in `sdk` need, and Swift, see [below](#swift).
- The programs are not signed. If macOS refuses to run the compiler, remove the mark of a download: `xattr -dr com.apple.quarantine .`
- On Windows only the compiler runs natively. The [simulator](#running-without-the-game) needs WSL and the package for Linux.

## Usage

```sh
bin/clang --target=ic10 -Os -S -I include examples/thermostat.c -o thermostat.ic10
```

If you have built the compiler yourself, it is `build/out/bin/clang`, here and below.

- Devices are available through the macros in [include/ic10.h](include/ic10.h). Names such as `d0`, `Temperature` and `Average` get into the program as written, so a new `LogicType` works without changes to the compiler.
- `-Os` usually gives the shortest program. If your calculations never produce NaN, `-ffinite-math-only` removes extra lines from comparisons. If the program is still too big, see [Fitting into 128 lines](guide/fitting.md).
- A program has to be one file, because there is no linker. Use `#include` for other files. For several chips see [below](#several-chips).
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

This takes the clang from this project and an ordinary Swift compiler from [swift.org](https://www.swift.org/install/), tested with Swift 6.4.4 for Linux. The compiler in Xcode cannot build for the chip, but it is enough for the simulator. What works and what does not is in the [guide](guide/swift.md).

For programs outside of this repository the module `IC10` is a Swift package, which Xcode and VS Code load from GitHub:

```swift
.package(url: "https://github.com/artem-shimanski/llvm-ic10", from: "0.2.0")
```

See [A project of your own](guide/own-project.md).

For other languages without C macros, [include/ic10_functions.h](include/ic10_functions.h) declares the same operations as functions: a call of `__ic10_load(0, "Temperature")` becomes the single instruction `l r0 d0 Temperature`.

## Running without the game

An ordinary compiler can build the same program for x86 or ARM and run it on virtual devices, also under a debugger or from Xcode. You do not need LLVM for that, only `cc` and Python 3.

```sh
python3 sdk/sim.py examples/thermostat.c
```

```
  tick 2 (1.0 s): d1 On = 1, d2 On = 0
  tick 42 (21.0 s): d1 On = 0
```

A block in the program describes the world around the chip and disappears in a build for IC10:

```c
SIMULATION {
  static double room = 280;
  room += sim_get(d1, On) ? 0.5 : -0.2;
  sim_set(d0, Temperature, room);
}
```

More in the guide [Simulation](guide/simulation.md).

## Several chips

A folder can hold the programs of several chips that read values from each other. In Swift a chip is a structure:

```swift
struct Dosing: Chip {
  let recipes = Link<Recipes>(d5)  // the housing of the other chip

  mutating func run() {
    while true {
      yield()
      guard let target = recipes.output else { continue }
      d1.on = d0.temperature < target.temperature
    }
  }
}
```

```sh
python3 sdk/build.py examples/swift/mixer    # a program for each chip
python3 sdk/sim.py examples/swift/mixer      # all of them together, without the game
```

It works in C and C++, too: see the guide [Several chips](guide/several-chips.md).

> [!NOTE]
> Reading the stack of another chip has been tested only in the emulator so far, not in the game.

## How it works

- A register holds a `double`. An `int` lives in it as its signed value, so one instruction adds numbers of either type. Code that wraps a result to 32 bits (3 more lines) appears only where an overflow is possible and defined: often for `unsigned`, rarely for `int`.
- Memory is the stack of the chip. An address is the number of a cell, and every value lives in the cell of its first byte.
- `r0`–`r7` pass arguments and results, `r8`–`r15` are preserved by calls, `ra` holds the line to return to, `sp` the top of the call stack.
- The stack of the chip holds the value for other chips, if the program publishes one, the frame of `main`, then global variables, then the call stack.
- After `return` from `main` the chip stays in a loop of `yield`.

## Limitations

- Memory is used by `sizeof`: a `double` takes 8 addresses and an `int` 4, so there is room for about 64 `double` or 128 `int`. Small types (`char`, `short`) save space in arrays.
- `float` is calculated with the precision of `double`.
- Memory cannot be read as another type, and the bits of a `double` are not available (`memcpy` or a `union` with `long long`). The compiler reports an error where it notices this.
- `memset` with a value other than zero is right only for arrays of `char`.
- There is no `memmove`, `printf`, `malloc`, exceptions, constructors of global objects, functions with a variable number of arguments, arrays of variable length, or functions that need more than 8 registers for arguments (`long long` takes two).
- Arrays are read with `get r db addr`. This works when the chip sits in an ordinary housing, but not in a slot of another machine, such as an air conditioner.
- Compile with `-S`: IC10 has no object files.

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
| `include/ic10_chips.h`, `sdk/swift/Chips.swift` | chips that work together |
| `sdk/build.py` | compiling a project of several chips |
| `include/ic10_native.h`, `include/ic10_sim.h` | the same macros for x86 and ARM, functions of the simulation |
| `sdk` | virtual devices and running without the game |
| `sdk/swift`, `sdk/swiftc.py` | the module `IC10` for Swift and compiling Swift for the chip |
| `skills/ic10` | a skill that teaches AI agents to write programs with this compiler |
| `Package.swift` | running programs from Xcode |
| `guide` | guides for those who write programs |
| `examples` | examples |
| `tests` | an emulator of IC10 and tests that compare the chip with a native run |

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
