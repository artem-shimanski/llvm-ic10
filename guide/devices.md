# Devices

A program reads and writes values of devices, such as `Temperature` and `On`. Each access is one line of the program, or a few where a number has to be calculated first.

## Four ways to reach a device

| | C and C++ | Swift |
|---|---|---|
| on a port | `load(d0, Temperature)` | `d0.temperature` |
| | `store(d1, On, 1)` | `d1.on = true` |
| by its label | `load_named("StructureVolumePump", "Hot Pump", On)` | `Device("StructureVolumePump", named: "Hot Pump").on` |
| | `store_named("StructureVolumePump", "Hot Pump", On, 1)` | the same, `= true` |
| all of a kind | `load_batch("StructureBattery", Charge, Sum)` | `Devices("StructureBattery").load(.charge, .sum)` |
| | `store_batch("StructureWallLight", On, 1)` | `Devices("StructureWallLight").store(.on, 1)` |
| by its ReferenceId | `load_id(id, On)` | `RemoteDevice(id: id).on` |
| | `store_id(id, On, 1)` | the same, `= true` |

**Ports** are the simplest. There are six of them, `d0` to `d5`, and `db` for the housing of the chip itself.

**Labels** need no port. The device only has to be in the same data network and to have the name that you gave it with the Labeller. In Swift give it a name in the program, too:

```swift
import IC10

let hotPump = Device("StructureVolumePump", named: "Hot Pump")

while true {
  yield()
  hotPump.on = d0.temperature < 293.15
}
```

**All devices of a kind** are read or written by one line, no matter how many there are. New ones take part without a change of the program.

**The ReferenceId** is a number that belongs to one device only. It is of use when one device tells the number of another.

## If a device is missing

| | Reading | Writing |
|---|---|---|
| port with nothing on it | stops the chip | stops the chip |
| label that nobody has | NaN | nothing happens |
| no devices of the kind | `Average` NaN, `Maximum` minus infinity, `Sum`, `Minimum` and `Count` 0 | nothing happens |
| wrong ReferenceId | stops the chip | stops the chip |

Also the chip stops if the device has no such value.

Test a device on a port that may be missing with `is_connected(d2)`, in Swift `d2.isConnected`. In Swift this works for labels, too.

NaN is not a number: every comparison with it is false, except `!=`. Decide what should happen then. Here the generator runs also if there is no battery:

```c
#include "ic10.h"

/* d0: generator */
int main(void) {
  for (;;) {
    yield();
    double level = load_batch("StructureBattery", Ratio, Average);
    store(d0, On, !(level > 0.9)); /* level < 0.9 would be false for NaN */
  }
}
```

Do not use `-ffinite-math-only` for such a program: it tells the compiler that there is no NaN.

## Many devices, one number

| C | Swift | |
|---|---|---|
| `Average` | `.average` | the mean |
| `Sum` | `.sum` | the sum |
| `Minimum` | `.minimum` | the smallest value |
| `Maximum` | `.maximum` | the largest value |
| `Count` | `.count` | how many devices there are |

To take only those with a label, use `load_batch_named` and `store_batch_named`, in Swift `Devices("StructureBattery").named("Main")`. `Count` ignores the label: this is a bug of the game, and the simulator behaves in the same way.

If you do not want to write down the kind, put any device of it on a port and ask for its `PrefabHash`. [examples/solar.c](../examples/solar.c) turns every solar panel of the base like this:

```c
double kind = load(d2, PrefabHash);
store_batch_hash(kind, Horizontal, 90);
```

```swift
Devices(prefabHash: d2.prefabHash).store(.horizontal, 90)
```

## Slots

A slot is a place for an item in a device. They are counted from 0.

| C and C++ | Swift |
|---|---|
| `load_slot(d0, 1, Quantity)` | `d0.slot(1).quantity` |
| `store_slot(d0, 1, Lock, 1)` | `d0.slot(1).lock = true` |
| `load_batch_slot("StructureBatteryCharger", 0, Charge, Sum)` | `Devices("StructureBatteryCharger").load(slot: 0, .charge, .sum)` |

The game knows items by the hash of their names. `hash` makes the same number:

```c
if (load_slot(d0, 0, OccupantHash) == hash("ItemIronOre"))
  store(d1, On, 1);
```

## Names

There are two kinds of names, and the compiler checks neither of them. A misspelled one compiles, and the chip stops in the game or finds no device.

- **Values**, such as `Temperature`. The Stationpedia in the game and the [wiki](https://stationeers-wiki.com) list the values of every device and tell which ones can be written.
- **Kinds**, such as `StructureVolumePump`. This is the *prefab name* in the Stationpedia, not the title of the page.

In C, write the names of values as they are. They become a part of the instruction, so a value from a new version of the game works at once.

In Swift, [Names.swift](../sdk/swift/Names.swift) has properties for the usual ones, and the compiler does check these. For all others write a string: `d0["NewName"]`. Switches such as `on`, `open` and `lock` are `Bool`, and `d0[.on]` gives the number.

All names have to be known at compile time. What can be chosen at run time are the port and the number of a slot or a value:

| | C and C++, with `ic10_functions.h` | Swift |
|---|---|---|
| port `i` | `__ic10_load(i, "Temperature")` | `Device(port: i).temperature` |
| value number `n` | `__ic10_load_type(0, n)` | `d0[number: n]` |

## Time and chance

- `yield()` waits for the next tick, half a second later.
- `sleep(5)` waits for five seconds. The chip watches nothing in this time.
- `random()` gives a number from 0 to 1.

## Numbers of values

They are needed only when a program chooses the value at run time. Everywhere else use the name, which is more reliable. The game has more values than this list.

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
