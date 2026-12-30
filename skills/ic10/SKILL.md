---
name: ic10
description: Write, simulate and compile programs for the programmable chips (IC10) of the game Stationeers in C, C++ or Swift with the llvm-ic10 compiler. Use when the user wants a Stationeers or IC10 script, asks to automate devices of a base, or has a program that does not fit into the chip or behaves wrong.
---

# IC10 programs in C, C++ and Swift

The llvm-ic10 compiler turns one source file into the text of an IC10 program, which the user pastes into the editor of the chip in the game. A simulator runs the same source on this computer with virtual devices.

## Setup

The commands below use `$IC10`, the top folder of llvm-ic10: the one with `bin/clang`, `include/` and `sdk/`. This file is `skills/ic10/SKILL.md` in it, so if you read it there, the folder is two levels up. If the skill was copied elsewhere, look for the folder or ask the user for it. In a repository that was built from source the compiler is `build/out/bin/clang` instead of `bin/clang`.

| To | You need |
|---|---|
| compile C and C++ | nothing else |
| use the simulator | Python 3 and a C compiler (`cc`), on Windows inside WSL |
| compile Swift for the chip | Python 3 and a Swift toolchain from swift.org, in `PATH` or `$SWIFTC`; the one in Xcode works only for the simulator |

Keep the user's programs in their own folder, not in `$IC10`. The simulator and the Swift compiler write temporary files to `$IC10/build`, so `$IC10` has to be writable.

## Workflow

1. **Find out the devices.** Which device is on which port (`d0`–`d5`), which are reached over the network, and what exactly should happen, including at the limits. Ask if the user has not said it; do not guess the wiring.
2. **Check the names** of properties and prefabs, see [Names](#names).
3. **Write the program** with a comment at the top that says what is on each port, and a `SIMULATION` block that plays the world around the chip.
4. **Compile and simulate** with one command. It runs the source natively, then the compiled program in an emulator of the chip. Both logs must show the same changes:

   ```sh
   python3 "$IC10/sdk/sim.py" program.c --ticks 400 --clang "$IC10/bin/clang"
   ```

   Read the log, not only the exit code. `ok` means that nothing stopped the run, not that the program does the right thing.
5. **Make the file for the game** and count its lines:

   ```sh
   "$IC10/bin/clang" --target=ic10 -Os -S -I "$IC10/include" program.c -o program.ic10
   python3 "$IC10/sdk/swiftc.py" program.swift -o program.ic10    # Swift
   wc -l program.ic10
   ```

   A program that is too big gives only a warning, and the exit code is still 0. Do not hand it over: see [When it does not fit](#when-it-does-not-fit).
6. **Tell the user** where the `.ic10` file is, how many of the 128 lines it takes, what to connect to each port, and which names you could not check. The simulator is not the game, so ask them to try the program there before they rely on it.

Change the source and compile again; do not edit the `.ic10` file by hand.

## Example in C

```c
#include "ic10.h"

/* d0: generator. Starts it when the batteries fall below 20 %, stops it
 * above 90 %. */

SIMULATION {
  static sim_device *battery;
  static double level = 0.5;
  if (sim_ticks() == 0)
    battery = sim_add("StructureBattery", "Main");
  level += sim_get(d0, On) ? 0.01 : -0.005;
  sim_set(battery, Ratio, level);
  SIM_CHECK(level > 0.15 && level < 0.95);
}

int main(void) {
  int running = 0;
  for (;;) {
    yield();
    double level = load_batch("StructureBattery", Ratio, Average);
    if (level < 0.2)
      running = 1;
    else if (level > 0.9)
      running = 0;
    store(d0, On, running);
  }
}
```

## The same in Swift

```swift
import IC10

// d0: generator. Starts it when the batteries fall below 20 %, stops it
// above 90 %.

let batteries = Devices("StructureBattery")
var running = false

while true {
  yield()
  let level = batteries.load(.ratio, .average)
  if level < 0.2 {
    running = true
  } else if level > 0.9 {
    running = false
  }
  d0.on = running
}

enum World {
  static var battery: SimDevice? = nil
  static var level = 0.5
}

@_cdecl("ic10_simulation")
func simulation() {
  if Sim.ticks == 0 { World.battery = Sim.add("StructureBattery", name: "Main") }
  World.level += Sim.d0.on ? 0.01 : -0.005
  World.battery?[.ratio] = World.level
  Sim.check(World.level > 0.15 && World.level < 0.95, "battery level")
}
```

More programs are in `$IC10/examples`.

## Devices

| | C and C++ | Swift |
|---|---|---|
| read | `load(d0, Temperature)` | `d0.temperature` |
| write | `store(d1, On, 1)` | `d1.on = true` |
| property without a Swift name | the same | `d0["NewName"]` |
| slot | `load_slot(d0, 1, Quantity)`, `store_slot(d0, 1, Lock, 1)` | `d0.slot(1).quantity`, `d0.slot(1).lock = true` |
| is something on the port | `is_connected(d0)` | `d0.isConnected` |
| all devices of a kind, read | `load_batch("StructureBattery", Charge, Sum)` | `Devices("StructureBattery").load(.charge, .sum)` |
| all devices of a kind, write | `store_batch("StructureWallHeater", On, 1)` | `Devices("StructureWallHeater").store(.on, 1)` |
| one device by its label, no port | `load_named("StructureVolumePump", "Hot Pump", On)`, `store_named` | `let pump = Device("StructureVolumePump", named: "Hot Pump")`, `pump.on = true` |
| only those with a label | `load_batch_named("StructureBattery", "Main", Charge, Sum)`, `store_batch_named` | `Devices("StructureBattery").named("Main")` |
| the kind of the device on a port | `load_batch_hash(load(d2, PrefabHash), Charge, Sum)`, `store_batch_hash` | `Devices(prefabHash: d2.prefabHash)` |
| device by ReferenceId | `load_id(id, On)`, `store_id(id, On, 1)` | `RemoteDevice(id: id).on` |
| hash of a text | `hash("ItemIronOre")` | `hash("ItemIronOre")` |
| time, chance | `yield()`, `sleep(5)`, `random()` | the same |

- `db` is the housing of the chip. Batch modes are `Average`, `Sum`, `Minimum`, `Maximum`, `Count`.
- In C, ports, properties and modes are bare words, prefabs and labels are string literals. None of them can be a variable. To choose a port at run time, include `ic10_functions.h` and use `__ic10_load(i, "Temperature")` and `__ic10_store(i, "On", 1)`; in Swift use `Device(port: i)`.
- In Swift, switches such as `on`, `open` and `lock` are `Bool`; `d0[.on]` is the number.
- The complete lists: `$IC10/include/ic10.h`, `$IC10/sdk/swift/IC10.swift`, `$IC10/sdk/swift/Names.swift`.
- Mathematics in C: there is no `math.h` on the chip. Include `ic10_math.h` for `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `exp`, `log`, `pow`, and use `__builtin_sqrt`, `__builtin_fabs`, `__builtin_floor`, `__builtin_fmin`, `__builtin_fmax`. Angles are in radians, while devices use degrees.

### How the game behaves

- One tick is 0.5 s. A chip runs at most 128 lines in a tick, so put `yield()` into every endless loop.
- Temperatures are in kelvin, pressures in kPa.
- Reading a port with nothing on it, or a property that the device does not have, stops the chip. Test optional devices with `is_connected`.
- If no device matches a batch read, `Average` is NaN and `Maximum` is minus infinity. Every comparison with NaN except `!=` is false: decide what the program should do then.
- Switch heaters, pumps and the like with two thresholds, as in the example, or they flicker around one.

## Several chips

Use more than one chip when a program does not fit or when parts of it are useful alone. A folder with the files is a project. Examples: `$IC10/examples/swift/mixer`, `$IC10/examples/mixer` in C, `$IC10/tests/sdk/chips/cpp` in C++.

```swift
// Recipes.swift
struct Recipes: Chip {
  struct Output { var temperature, pressure: Double }
  mutating func run() {
    while true {
      yield()
      publish(Output(temperature: 750, pressure: 23_600))
    }
  }
}

// Dosing.swift
struct Dosing: Chip {
  let recipes = Link<Recipes>(d5)   // or Link<Recipes>(named: "Recipes"), without a port
  mutating func run() {
    while true {
      yield()
      guard let target = recipes.output else { continue }
      d1.on = d0.temperature < target.temperature
    }
  }
}

// main.swift: only the simulation
let recipes = Sim.chip(Recipes.self)
let dosing = Sim.chip(Dosing.self)
Sim.connect(dosing.d5, recipes.db)
var room = 290.0
Sim.run(ticks: 400) {
  room += dosing.d1.on ? 1 : -0.2
  dosing.d0.temperature = room
}
```

| | Swift | C++ | C |
|---|---|---|---|
| a chip | `struct Dosing: Chip`, `mutating func run()` | `struct Dosing : Chip`, `void run()` | `CHIP(dosing) { ... }` |
| publish | `publish(Output(...))` | `publish(Output{...})` | `publish(value)` |
| read by port | `Link<Recipes>(d5)`, `.output` | `Link<Recipes> recipes{5}`, `.output()` | `receive(d5, &target)` |
| read by label | `Link<Recipes>(named: "Recipes")` | `Link<Recipes> recipes{"Recipes"}` | `receive_named("Recipes", &target)` |
| simulation | `Sim.chip`, `Sim.run(ticks:)` | `sim_add_chip<Dosing>("Dosing")`, `SIM_RUN(400)` | `sim_add_chip("Dosing", dosing)`, `SIM_RUN(400)` |

```sh
python3 "$IC10/sdk/sim.py" project --clang "$IC10/bin/clang"   # both runs, reports the first difference
python3 "$IC10/sdk/build.py" project                           # project/NAME.ic10 for all chips and their lines
```

- The result is `nil` or false until the other chip has published something. Decide what is safe then, such as pumps off. A chip without power keeps its last value.
- Call `publish` in one place of the loop: every call takes its own lines.
- Keep the state in properties of the chip. Variables outside of the chips do not compile in a project.
- There are no events. For a command publish a counter: a new number is a new command.
- Tell the user which housing goes on which port, or which labels the housings need, and that every program goes into its own chip. After a change of `Output` both programs have to be replaced.
- Reading the stack of another chip has not been tested in the game yet. Say so.

## Names

The compiler has no list of names. `load(d0, Temprature)` compiles without a warning and stops the chip in the game. So do not invent names or take them from memory when unsure:

- Look a device up on the [Stationeers wiki](https://stationeers-wiki.com) or ask the user to open it in the Stationpedia in the game. Both list the properties that can be read and written, and the prefab name such as `StructureSolarPanel`.
- `$IC10/sdk/swift/Names.swift` lists common properties with their spelling. It is not complete, and no device has all of them.
- If a name stays unchecked, say so.

The simulator helps only partly. Devices on ports accept any name, and a value that nobody has set reads as 0, with a note at the end of the log. Such a note means a misspelled name or a gap in your `SIMULATION`. To have a wrong name stop the run, put a strict device on the port:

```c
SIMULATION {
  if (sim_ticks() == 0) {
    sim_device *sensor = sim_add("StructureGasSensor", 0);
    sim_connect(d0, sensor);
    sim_set(sensor, Temperature, 290);
  }
}
```

## The simulated world

| C and C++ | Swift | |
|---|---|---|
| `sim_set(d0, Temperature, 290)` | `Sim.d0.temperature = 290` | what the program will read |
| `sim_get(d1, On)` | `Sim.d1.on` | what the program has written |
| `sim_set_slot`, `sim_get_slot` | `Sim.d0.slot(1)` | slots |
| `sim_add("StructureBattery", "Main")` | `Sim.add("StructureBattery", name: "Main")` | one more device on the network; do it once, at tick 0 |
| `sim_connect(d3, device)` | `Sim.connect(Sim.d3, device)` | put it on a port; `0` or `nil` leaves the port empty |
| `sim_ticks()`, `sim_time()` | `Sim.ticks`, `Sim.time` | ticks, seconds |
| `SIM_CHECK(x < 5)` | `Sim.check(x < 5, "message")` | stop with an error |
| `sim_print("%g\n", x)` | | print to the log |

- The block runs before every tick, and nothing of it gets into the program for the chip. Keep its state in `static` variables, in Swift in static properties of an `enum`.
- Let the world react to the program: a heater that is on warms the room. Then drive it through every case that the program handles, and put the goal into `SIM_CHECK`.
- Do not prepare the world in `main()`.
- For several separate cases write a file with `SCENARIO` blocks and pass it with `--scenarios`; `$IC10/include/ic10_sim.h` explains it.
- Options of `sim.py`: `--ticks N` (200 by default), `--trace` prints every write and not only changes, `--chip file.ic10` runs a finished program.

## Limits

- The chip takes 128 lines, 4096 bytes and 90 characters in a line. The program is one source file; use `#include` for more.
- Memory is 512 cells for all arrays, variables that do not fit into registers, and calls. A `double` takes 8 of them and an `int` 4: about 64 `double` or 128 `int`.
- There is no heap and no text: no `malloc`, `printf`, `memmove`, exceptions or global objects with constructors. In Swift no classes, `String` or `Array` that changes; structures, enumerations, optionals, generics and tuples work.
- `Int` in Swift has 32 bits on the chip and 64 in the simulator. Large counters and products can differ there.
- In Swift an overflow stops the chip in a loop of `yield`.
- `float` has the precision of `double` on the chip, but not in the native run. Use `double`.

## When it does not fit

Measure after every step with `wc -l`; the effect depends on the program.

1. Do the same work once. Three sensors handled by three copies of a calculation took 29 lines, a call of one `__attribute__((noinline))` function 20, and a loop over the ports 15.
2. Use batch writes and reads instead of one access per device.
3. Use `-Os`. If no calculation can give NaN, add `-ffinite-math-only`: 29 lines became 23. Do not add it to a program that relies on what happens with NaN, such as an average over no devices.
   Minimum, maximum and limits such as `x < 0 ? 0 : x > 100 ? 100 : x` get shorter with `-mllvm -ic10-fast-minmax`, for `swiftc.py` and `build.py` with `--fast-minmax`. The same condition: no NaN in them.
4. Use `int` or `double` for counters, not `unsigned`: keeping it within 32 bits takes more lines at every step.
5. In Swift, `--unchecked` for `swiftc.py` removes the checks for overflow: a small counter went from 22 lines to 10. Do that only if the numbers cannot get that large.
6. Leave out conveniences: displays, statistics, optional devices. Ask the user which ones they can do without.
7. Split the work between two chips, see [Several chips](#several-chips).

## When something goes wrong

| Message | Meaning |
|---|---|
| `nothing is connected to d2` | the program reads or writes an empty port |
| `cannot read X of Y: nobody has set it` | a misspelled name, or the world does not set the value |
| `note: d0 X was read as 0, nobody has set it` | the same on a port that is not strict |
| `without yield, the rest of the tick is lost` | a loop has no `yield()` |
| `an endless loop?` | a loop has neither `yield()` nor access to devices |
| `the program needs a heap` | Swift: a class, a `String` or an `Array` that changes |
| `the program takes N lines, the chip holds 128` | see [When it does not fit](#when-it-does-not-fit) |
| native run and emulator differ | first look for `Int` or `float` that has another size there, otherwise it may be a bug of the compiler: tell the user and keep the smallest program that shows it |
