# Getting started

This guide makes a thermostat: a chip that reads a gas sensor and switches a heater. The commands run in the folder of the project, a [release package](../README.md#download) or a [build of your own](../README.md#building). In a build the compiler is `build/out/bin/clang` instead of `bin/clang`.

## 1. Write the program

Save this as `heater.c`:

```c
#include "ic10.h"

/* d0: gas sensor, d1: wall heater. Keeps the room at 18 to 22 °C. */

int main(void) {
  for (;;) {
    yield();
    double celsius = load(d0, Temperature) - 273.15;
    if (celsius < 18)
      store(d1, On, 1);
    if (celsius > 22)
      store(d1, On, 0);
  }
}
```

Or this as `heater.swift`:

```swift
import IC10

// d0: gas sensor, d1: wall heater. Keeps the room at 18 to 22 °C.

while true {
  yield()
  let celsius = d0.temperature - 273.15
  if celsius < 18 { d1.on = true }
  if celsius > 22 { d1.on = false }
}
```

What to notice:

- **The loop never ends.** A chip works as long as it has power, and after the end of `main` it does nothing more.
- **`yield()` waits for the next tick**, half a second later. A chip runs at most 128 lines in a tick. A loop without `yield` is cut off at a place that you do not choose.
- **There are two limits, 18 and 22.** With a single one the heater would go on and off all the time.
- **The game counts in kelvin** and in kilopascals.

## 2. Run it without the game

This needs Python 3 and an ordinary C compiler, for Swift also `swiftc`. The IC10 compiler is not involved.

```sh
python3 sdk/sim.py heater.c
```

Nothing sets the temperature yet, so the sensor shows 0 K and the heater goes on. For a room that gets warm and cold, describe it in the same file. In C put this before `main`:

```c
SIMULATION {
  static double room = 285;
  room += sim_get(d1, On) ? 0.2 : -0.1;
  sim_set(d0, Temperature, room);
}
```

In Swift add this at the end:

```swift
enum World { static var room = 285.0 }

@_cdecl("ic10_simulation")
func simulation() {
  World.room += Sim.d1.on ? 0.2 : -0.1
  Sim.d0.temperature = World.room
}
```

Now the log shows every change that the program makes:

```
  tick 2 (1.0 s): d1 On = 1
  tick 54 (27.0 s): d1 On = 0
  tick 95 (47.5 s): d1 On = 1
```

The world stays out of the program for the chip, so it can remain in the file. [Simulation](simulation.md) has the rest: checks, more devices, the debugger.

## 3. Compile it for the chip

```sh
bin/clang --target=ic10 -Os -S -I include heater.c -o heater.ic10
python3 sdk/swiftc.py heater.swift -o heater.ic10
```

For Swift you need a compiler from [swift.org](https://www.swift.org/install/), see [Swift](swift.md).

The result is a text file, for the program in C this one:

```
yield
l r0 d0 Temperature
add r0 r0 -273.15
blt r0 18 5
j 6
s d1 On 1
bgt r0 22 8
j 0
s d1 On 0
j 0
```

If it is too big for the chip, the compiler prints a warning and still writes the file. See [Fitting into 128 lines](fitting.md).

It is worth checking the compiled program as well. This runs the source and then the compiled text in an emulator of the chip. Both have to show the same changes:

```sh
python3 sdk/sim.py heater.c --clang bin/clang
```

## 4. Take it to the game

1. Copy the text of `heater.ic10` into the editor of the chip.
2. Put the chip into a housing, and set the screws of the housing: `d0` to the gas sensor, `d1` to the heater.
3. Switch the housing on.

The simulator is not the game. Watch the program there for a while before you rely on it.

To change something, change the source and compile again. The `.ic10` file is not meant for editing: its jumps are line numbers, so an added line breaks them.

## Next

- Pumps by their labels, all batteries at once, slots: [Devices](devices.md)
- Finished programs: [examples](../examples)
