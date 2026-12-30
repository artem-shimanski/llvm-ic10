# Simulation

An ordinary compiler can build the same program for your computer and run it on virtual devices. This needs Python 3 and a C compiler (`cc`), for Swift also `swiftc`, and on Windows WSL. The IC10 compiler is not needed.

```sh
python3 sdk/sim.py examples/thermostat.c
python3 sdk/sim.py examples/swift/thermostat.swift
```

The console shows the changes that the program makes:

```
  tick 2 (1.0 s): d1 On = 1, d2 On = 0
  tick 42 (21.0 s): d1 On = 0
```

`ok` at the end means that nothing has stopped the run. Whether the program does the right thing is for you to see, or for [checks](#checks).

## The world around the chip

At the start there is something on every port, and values that nobody has set are 0. To make them change, describe the world in the same file. In C and C++ this is a block:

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

In Swift it is a function with a fixed name:

```swift
import IC10

while true {
  yield()
  d1.on = d0.temperature < 293.15
}

enum World { static var room = 280.0 }

@_cdecl("ic10_simulation")
func simulation() {
  World.room += Sim.d1.on ? 0.5 : -0.2
  Sim.d0.temperature = World.room
}
```

It runs before every tick, and nothing of it gets into the program for the chip.

Let the world answer to what the program does: a heater that is on warms the room. Only then does the run show whether the program gets where it should.

| C and C++ | Swift | |
|---|---|---|
| `sim_set(d0, Temperature, 290)` | `Sim.d0.temperature = 290` | what the program will read |
| `sim_get(d1, On)` | `Sim.d1.on` | what the program has written |
| `sim_set_slot(d0, 1, Quantity, 5)`, `sim_get_slot` | `Sim.d0.slot(1).quantity = 5` | slots |
| `sim_add("StructureBattery", "Main")` | `Sim.add("StructureBattery", name: "Main")` | one more device in the network |
| `sim_connect(d3, device)` | `Sim.connect(Sim.d3, device)` | put it on a port; `0` or `nil` leaves the port empty |
| `sim_ticks()`, `sim_time()` | `Sim.ticks`, `Sim.time` | ticks and seconds since the start |
| `SIM_CHECK(x < 5)` | `Sim.check(x < 5, "message")` | stop with an error |
| `sim_print("%g\n", x)` | | print to the console |

Rules for this code:

- Keep its state in `static` variables, in Swift in static properties of an `enum`. The variables of the program belong to the chip.
- It has to compile for the chip, too. In C put standard headers and what needs them into `#ifndef __ic10__`, before `ic10.h`, which defines the macros `sleep` and `random`.
- Do not set up the world in `main()`. When a compiled program runs, `main()` runs in the emulator, and the `sim_` calls are no longer there.

## More devices

Batch access and labels need devices that are on no port. Add them once, at the first tick:

```c
#include "ic10.h"

/* d0: generator. Runs while the batteries are less than half full. */

SIMULATION {
  static sim_device *battery;
  static double level = 0.4;
  if (sim_ticks() == 0)
    battery = sim_add("StructureBattery", "Main");
  level += sim_get(d0, On) ? 0.01 : -0.01;
  sim_set(battery, Ratio, level);
  SIM_CHECK(level > 0.3 && level < 0.6);
}

int main(void) {
  for (;;) {
    yield();
    store(d0, On, load_batch("StructureBattery", Ratio, Average) < 0.5);
  }
}
```

Devices of `sim_add` are strict: the run stops when the program reads a value that nobody has set. A port accepts every name, and a note at the end of the log lists what was read as 0. **Such a note is worth a look**, since it often is a misspelled name:

```
  note: d0 Temprature was read as 0, nobody has set it
```

To have the run stop there, put a strict device on the port with `sim_connect`.

## Checks

`SIM_CHECK` and `Sim.check` stop the run if a condition is false, as in the example above. So a program can say by itself whether it works, also after a later change.

For several separate cases write them into a file of their own. Each one starts with a fresh chip and fresh devices, and moves the time itself:

```c
#include "ic10_sim.h"

SCENARIO(heats_a_cold_room) {
  sim_set(d0, Temperature, 280);
  sim_run(2);
  SIM_CHECK(sim_get(d1, On) == 1);
}

SCENARIO(leaves_a_warm_room_alone) {
  sim_set(d0, Temperature, 300);
  sim_run(2);
  SIM_CHECK(sim_get(d1, On) == 0);
}
```

```sh
python3 sdk/sim.py heater.c --scenarios heater.sim.c
python3 sdk/sim.py heater.c --scenarios heater.sim.c heats_a_cold_room    # one of them
```

The file is in C or C++, and the program may be in Swift. The `SIMULATION` block does not run then. A program that begins with `yield()` does nothing else in its first tick, so give it two. A longer example is [tests/sdk/thermostat.sim.c](../tests/sdk/thermostat.sim.c).

## Checking the compiled program

The run on your computer does not know the limits of the chip and does not find mistakes of the compiler. Before you take a program to the game, let the simulator run the compiled text as well:

```sh
python3 sdk/sim.py heater.c --clang bin/clang      # compiles it, too
python3 sdk/sim.py heater.c --chip heater.ic10     # a finished file
```

Compare the two logs. They should be the same. If they differ, look first for `Int` in Swift, which has 32 bits on the chip and 64 here, and for `float`, which has the precision of `double` on the chip.

## Options

| Option | Effect |
|---|---|
| `--ticks 1000` | the length of the run, 200 ticks (100 s) by default |
| `--trace` | print every write, not only changes |
| `--clang bin/clang` | then run the program compiled for the chip |
| `--chip program.ic10` | then run this compiled program |
| `--scenarios file.sim.c` | run the cases from this file |

A [project of several chips](several-chips.md#the-simulation) takes `--ticks`, `--trace` and `--clang`.

## Debugger

The program is an ordinary executable, `build/sim/` and the name of the file:

```sh
python3 sdk/sim.py examples/thermostat.c --build-only
lldb build/sim/thermostat
```

Breakpoints are in `thermostat.c`, and the variables have their names.

## Xcode

This is about the programs of this repository. For a project that takes `IC10` from GitHub, and for VS Code, see [A project of your own](own-project.md).

The programs also run right from Xcode, with breakpoints, variables and completion. You need neither the IC10 compiler nor a separate Swift for that. Tested with Xcode 27.2 (Swift 6.4.2).

1. Open the folder of the repository: File → Open or `open -a Xcode Package.swift`.
2. Next to the Run button choose the scheme of a program, such as `thermostat` or `thermostat-swift`, and the device **My Mac**. Xcode may choose a connected iPhone by itself, and a program does not run there.
3. Press Run. The log of ticks appears in the console.

To add a program, put the file into `examples` or another folder of the repository and add a line to the list `programs` in [Package.swift](../Package.swift). The scheme appears by itself and has the name of the file, with `-swift` at the end for Swift. Without the line Xcode does not see a new file. For a project of several chips add its folder to `projects` or `swiftProjects`; new files in the folder then need no line.

- Set `--ticks 1000` and `--trace` in Product → Scheme → Edit Scheme → Run → Arguments. `--chip` works there too, but needs the full path of the `.ic10` file.
- The program runs in a thread of its own and the world in the main one. While the program is stopped, virtual time stands still.
- `swift run thermostat --ticks 1000` does the same without Xcode.
- Xcode does not make the `.ic10` file. Compile the program in a terminal.

## Messages

| Message | Meaning |
|---|---|
| `nothing is connected to d2` | the program uses a port that is empty |
| `cannot read X of Y: nobody has set it` | a misspelled name, or the world does not set the value |
| `note: d0 X was read as 0, nobody has set it` | the same on a port that is not strict |
| `without yield, the rest of the tick is lost` | a loop has no `yield()` |
| `an endless loop?` | a loop has neither `yield()` nor access to devices |
| `there is no device with ReferenceId` | a wrong number for `load_id` or `RemoteDevice` |

## What is not the same as in the game

- Devices have no behaviour of their own. All of it comes from your world.
- `sleep` is rounded up to whole ticks. How exactly the game does it has not been checked.
- `ic10_line` in a native run and the network channels `db:0` are not supported.
- `random` gives the same numbers in every run.
- The emulator follows the wiki and other emulators, not the code of the game.
