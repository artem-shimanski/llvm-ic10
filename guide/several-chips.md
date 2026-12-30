# Several chips

Use more than one chip if a program does not fit into 128 lines, or if its parts are useful alone. One chip publishes a value, others read it.

> [!NOTE]
> Reading the stack of another chip has been tested only in the emulator so far, not in the game. Try a small project there first.

## A project

A project is a folder. Every chip is a structure with the protocol `Chip`: its properties are its memory, and `run()` never returns. This one has three files.

```swift
// Recipes.swift
import IC10

/// d0: dial, 1 for the recipe
struct Recipes: Chip {
  struct Output {  // what others can read
    var temperature: Double
    var isActive: Bool
  }

  mutating func run() {
    while true {
      yield()
      publish(Output(temperature: 750, isActive: d0.setting == 1))
    }
  }
}
```

```swift
// Dosing.swift
import IC10

/// d0: gas sensor, d1: pump, d5: housing of the chip with the recipes
struct Dosing: Chip {
  let recipes = Link<Recipes>(d5)

  mutating func run() {
    while true {
      yield()
      guard let target = recipes.output else {
        d1.on = false
        continue
      }
      d1.on = target.isActive && d0.temperature < target.temperature
    }
  }
}
```

```swift
// main.swift
import IC10

// The world, only for the simulator.
let recipes = Sim.chip(Recipes.self)
let dosing = Sim.chip(Dosing.self)
Sim.connect(dosing.d5, recipes.db)
var tank = 300.0

Sim.run(ticks: 400) {
  recipes.d0.setting = Sim.ticks > 10 ? 1 : 0
  if dosing.d1.on { tank += 5 }
  dosing.d0.temperature = tank
}
Sim.check(tank >= 750 && tank < 760, "temperature")
```

```sh
python3 sdk/sim.py project                      # all chips together, without the game
python3 sdk/sim.py project --clang bin/clang    # the same, then with the compiled programs
python3 sdk/build.py project                    # Recipes.ic10 and Dosing.ic10
```

In the game each program goes into a chip of its own. Connect `d5` of the housing with `Dosing` to the housing with `Recipes`.

## In C and C++

| | Swift | C++ | C |
|---|---|---|---|
| a chip | `struct Dosing: Chip` | `struct Dosing : Chip` | `CHIP(dosing) { ... }` |
| publish a value | `publish(Output(...))` | `publish(Output{...})` | `publish(value)` |
| read it, by port | `Link<Recipes>(d5)`, `.output` | `Link<Recipes> recipes{5}`, `.output()` | `receive(d5, &target)` |
| read it, by the label of the housing | `Link<Recipes>(named: "Recipes")` | `Link<Recipes> recipes{"Recipes"}` | `receive_named("Recipes", &target)` |
| add it to the simulation | `Sim.chip(Dosing.self)` | `sim_add_chip<Dosing>("Dosing")` | `sim_add_chip("Dosing", dosing)` |
| run the simulation | `Sim.run(ticks: 400) { ... }` | `SIM_RUN(400) { ... }` | `SIM_RUN(400) { ... }` |

The same project in C:

```c
// recipes.h
#ifndef RECIPES_H
#define RECIPES_H

typedef struct {
  double temperature;
  int active;
} Target;

#endif
```

```c
// recipes.c
#include "ic10.h"
#include "recipes.h"

/* d0: dial, 1 for the recipe */
CHIP(recipes) {
  for (;;) {
    yield();
    publish((Target){750, load(d0, Setting) == 1});
  }
}
```

```c
// dosing.c
#include "ic10.h"
#include "recipes.h"

/* d0: gas sensor, d1: pump, d5: housing of the chip with the recipes */
CHIP(dosing) {
  for (;;) {
    yield();
    Target target;
    if (receive(d5, &target))
      store(d1, On, target.active && load(d0, Temperature) < target.temperature);
    else
      store(d1, On, 0);
  }
}
```

```c
// main.c
#include "ic10.h"

CHIP(recipes);
CHIP(dosing);

int main(void) {
  sim_chip *a = sim_add_chip("Recipes", recipes);
  sim_chip *b = sim_add_chip("Dosing", dosing);
  sim_connect(sim_port(b, d5), sim_port(a, db));
  double tank = 300;
  SIM_RUN(400) {
    sim_set(sim_port(a, d0), Setting, sim_ticks() > 10);
    tank += 5 * sim_get(sim_port(b, d1), On);
    sim_set(sim_port(b, d0), Temperature, tank);
  }
  SIM_CHECK(tank >= 750 && tank < 760);
}
```

There is no linker for the chip. A program consists of the file with the chip and of the files of the project without any chip. What two chips have in common belongs into a header or into such a file.

Larger examples: [examples/swift/mixer](../examples/swift/mixer), [examples/mixer](../examples/mixer) in C and [tests/sdk/chips/cpp](../tests/sdk/chips/cpp) in C++.

## The value

- It is a structure of numbers, `Bool` and enumerations without values. Pointers and optionals are not possible.
- A chip has one type of value. A new value replaces the previous one as a whole, so a reader never sees half of it.
- Both chips have to be compiled from the same declaration. After a change of `Output` replace both programs in the game. A reader with an old program sees no value.
- Publishing takes about two lines and one more for each field. Reading takes about four, and one for each field that is used. So call `publish` in one place of the loop, and keep what `output` gives in a constant.

## What a reader has to expect

**No value.** Reading gives `nil`, in C and C++ false, if there is no chip, if it has not published anything yet, or if its value has another type. This happens every time the base starts. Decide what is safe then, such as pumps off. A device on the port that is no housing with a chip stops the program.

**An old value.** A chip without power or with an error keeps the last value that it has published. If that matters, publish a counter and check that it changes:

```swift
// Watch.swift
import IC10

struct Sender: Chip {
  struct Output { var beat: Double }
  var beat = 0.0

  mutating func run() {
    while true {
      yield()
      beat = beat < 1000 ? beat + 1 : 0
      publish(Output(beat: beat))
    }
  }
}

/// d1: alarm, d5: housing of the sender
struct Watch: Chip {
  let sender = Link<Sender>(d5)
  var last = -1.0
  var silence = 0.0

  mutating func run() {
    while true {
      yield()
      let beat = sender.output?.beat ?? -1
      silence = beat == last ? silence + 1 : 0
      last = beat
      d1.on = silence > 4
    }
  }
}
```

**A delay.** Chips run one after another, and the order is not known. A value arrives in the same tick or in the next one.

**No events.** A value stays until the next one replaces it, so a reader cannot tell a new command from an old one. Publish a counter of commands together with the command. A new number is a new command.

## Labels instead of ports

`Link<Recipes>(named: "Recipes")` finds the housing by the name that the Labeller gave it, anywhere in the network. It takes as many lines as a port, but they are longer.

It looks for an ordinary housing, `StructureCircuitHousing`. For the compact one write `Link<Recipes>(named: "Recipes", housing: "StructureCircuitHousingCompact")`, in C `receive_named_in`. Give every housing a label of its own.

## Variables

Keep the state of a chip in its properties, in C in variables of the `CHIP` function. A variable outside of the chips is an error in a project, because the chips would share it in the simulator and not in the game. Constants are fine.

In Swift this is the check of Swift 6, and `nonisolated(unsafe)` turns it off for a variable. Programs of one file may have such variables.

## The simulation

The main of the project (`main.swift`, `main.c` or `main.cpp`) is the world, and nothing of it gets into the programs. Every chip has ports of its own and a housing with its name as the label. Everything else is as in [Simulation](simulation.md), and only the ports are written differently: `dosing.d0` in Swift, `sim_port(b, d0)` in C.

With `--clang` the simulator compiles all chips, runs them in the emulator and reports the first difference between the two runs.

## Building

```sh
python3 sdk/build.py examples/swift/mixer                  # all chips
python3 sdk/build.py examples/swift/mixer --chip Dosing    # one of them
```

It writes a file for every chip into the folder of the project, or into the one from `-o`, and shows how much of the 128 lines and 4096 bytes each one takes. More options for clang: `--flag=-ffinite-math-only`.
