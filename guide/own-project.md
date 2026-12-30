# A project of your own: Xcode and VS Code

Your programs do not have to live in this repository. In Swift the module `IC10` is a package, and Xcode and VS Code load it from GitHub. In C and C++ the editor only needs the path of the headers.

This is for writing, running and debugging in the simulator. Compiling for the chip needs the [compiler](../README.md#download) as well, see [below](#compiling-for-the-chip).

## A Swift package

This works in Xcode, in VS Code and without either of them. The folder looks like this:

```
Package.swift
Sources/Heater/Heater.swift
Sources/Heater/main.swift
```

```swift
// swift-tools-version:6.0
import PackageDescription

let package = Package(
  name: "my-chips",
  dependencies: [
    .package(url: "https://github.com/artem-shimanski/llvm-ic10", from: "0.2.0")
  ],
  targets: [
    .executableTarget(
      name: "Heater",
      dependencies: [.product(name: "IC10", package: "llvm-ic10")])
  ])
```

Version 0.1.0 cannot be used in this way. To take the latest state instead of a version, write `branch: "main"` in place of `from: "0.2.0"`.

The program is a structure with the protocol `Chip`, also if there is only one chip:

```swift
// Heater.swift
import IC10

/// d0: gas sensor, d1: wall heater
struct Heater: Chip {
  mutating func run() {
    while true {
      yield()
      d1.on = d0.temperature < 293.15
    }
  }
}
```

The file `main.swift` is the world around it. It does not get into the program for the chip.

```swift
// main.swift
import IC10

let heater = Sim.chip(Heater.self)
var room = 280.0

Sim.run(ticks: 200) {
  room += heater.d1.on ? 0.5 : -0.2
  heater.d0.temperature = room
}
```

```sh
swift run Heater
swift run Heater --ticks 1000 --trace
```

For another program add a folder in `Sources` and an `executableTarget`. More in [Several chips](several-chips.md).

## Xcode

Open the folder of the package: File → Open. Choose the scheme and the device **My Mac**, and press Run. With one program in the package the scheme has the name of the package, `my-chips`; with several, each program has a scheme of its own. Breakpoints work in the chip and in `main.swift`. The compiler of Xcode is enough.

In an ordinary Xcode project:

1. Create a project from the template macOS → Command Line Tool.
2. File → Add Package Dependencies…, enter `https://github.com/artem-shimanski/llvm-ic10`, choose the version, and add the library `IC10` to the target of the tool.
3. Add `Heater.swift` and put the world into `main.swift`, as above.

Keep all files of one program in one folder without subfolders: that folder is what you compile for the chip.

## VS Code

### Swift

1. Install Swift, or Xcode on a Mac, and the extension [Swift](https://marketplace.visualstudio.com/items?itemName=swiftlang.swift-vscode).
2. Open the folder of the package. The extension downloads the dependency and makes a configuration for running and debugging every program.
3. Press Run or Debug above the code of `main.swift` or in the view Run and Debug.

For options of the simulator add them to the configuration in `.vscode/launch.json`: `"args": ["--ticks", "1000"]`.

### C and C++

There is no package manager here, and none is needed. Unpack a [release](../README.md#download) or clone the repository, and give the editor its path. Replace `/path/to/llvm-ic10` in the files below.

For completion with the extension [C/C++](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools) write `.vscode/c_cpp_properties.json`:

```json
{
  "version": 4,
  "configurations": [
    { "name": "IC10", "includePath": ["/path/to/llvm-ic10/include"] }
  ]
}
```

With the extension clangd write `compile_flags.txt` in the folder of the programs instead:

```
-I/path/to/llvm-ic10/include
```

Tasks for the open file go into `.vscode/tasks.json`. Terminal → Run Build Task then runs it in the simulator, and Terminal → Run Task compiles it for the chip:

```json
{
  "version": "2.0.0",
  "tasks": [
    {
      "label": "IC10: simulate",
      "type": "process",
      "command": "python3",
      "args": ["/path/to/llvm-ic10/sdk/sim.py", "${file}"],
      "group": { "kind": "build", "isDefault": true },
      "problemMatcher": "$gcc"
    },
    {
      "label": "IC10: compile for the chip",
      "type": "process",
      "command": "/path/to/llvm-ic10/bin/clang",
      "args": [
        "--target=ic10", "-Os", "-S", "-I", "/path/to/llvm-ic10/include",
        "${file}", "-o", "${fileDirname}/${fileBasenameNoExtension}.ic10"
      ],
      "problemMatcher": "$gcc"
    },
    {
      "label": "IC10: build for the debugger",
      "type": "process",
      "command": "python3",
      "args": ["/path/to/llvm-ic10/sdk/sim.py", "${file}", "--build-only"],
      "problemMatcher": "$gcc"
    }
  ]
}
```

To debug the open file with the extension [LLDB DAP](https://marketplace.visualstudio.com/items?itemName=llvm-vs-code-extensions.lldb-dap) add `.vscode/launch.json`:

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "IC10: debug",
      "type": "lldb-dap",
      "request": "launch",
      "program": "/path/to/llvm-ic10/build/sim/${fileBasenameNoExtension}",
      "preLaunchTask": "IC10: build for the debugger"
    }
  ]
}
```

On Windows do this inside WSL.

## Compiling for the chip

The editors run the program in the simulator only. For the `.ic10` files use the compiler from a [release](../README.md#download) or from your own build, in a terminal:

```sh
python3 /path/to/llvm-ic10/sdk/build.py Sources/Heater
python3 /path/to/llvm-ic10/sdk/sim.py Sources/Heater --clang /path/to/llvm-ic10/bin/clang
```

The first line writes `Sources/Heater/Heater.ic10`. The second one runs the source and the compiled program and compares them. For Swift this needs `swiftc` from [swift.org](https://www.swift.org/install/), not the one of Xcode, see [Swift](swift.md#the-compiler).

Take the compiler and the package from the same version.
