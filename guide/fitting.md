# Fitting into 128 lines

The chip takes 128 lines, 4096 bytes and 90 characters in a line. The compiler warns if a program is larger and still writes the file, so look at the warnings.

```sh
wc -l program.ic10
python3 sdk/build.py project    # for a project: lines and bytes of every chip
```

Lines are usually what runs out first. The numbers in this guide come from small programs, compiled with `-Os`. The effect in yours can be different, so measure after every step.

## What takes lines

| | Lines |
|---|---|
| read or write a value of a device | 1 |
| arithmetic, comparison, mathematics such as `sin` | 1 |
| a condition with a jump, also on `is_connected` | 1 or 2 |
| the smaller or the larger of two numbers | 1 to 5, see [step 5](#5-flags-of-the-compiler) |
| keeping a number between two constants | 1 to 3, see there |
| a value in memory: an array, a variable that found no register | 1 for each access, and more to calculate the address |
| keeping an `unsigned`, or an `int` that may overflow, within 32 bits | 3 |
| a check of Swift for an overflow | 1 to 4 |
| a call of a function that is not inlined | 1, and a few more to save registers |

Read the `.ic10` file. It is short, and a part that is longer than you expect usually shows at once.

## 1. Do the same work once

Several branches that write the same devices repeat these writes. Choose the numbers first and write them once:

```c
/* 23 lines */
if (load(d0, Setting) == 1) {
  store(d1, Setting, 2000);
  store(d2, Setting, 1200);
  store(d3, On, 1);
} else if (load(d0, Setting) == 2) {
  /* the same with other numbers, and so on */
}
```

```c
/* 16 lines */
double dial = load(d0, Setting), pressure = 0, temperature = 0;
if (dial == 1) { pressure = 2000; temperature = 1200; }
if (dial == 2) { pressure = 5000; temperature = 460; }
if (dial == 3) { pressure = 1500; temperature = 1000; }
store(d1, Setting, pressure);
store(d2, Setting, temperature);
store(d3, On, pressure > 0);
```

Every `load` is a line, too. Keep a value that you need twice in a variable.

## 2. Use a loop over ports, without an array

This controls three rooms, with sensors on `d0` to `d2` and heaters on `d3` to `d5`. Written out three times it takes 23 lines, as a loop 14:

```c
#include "ic10.h"
#include "ic10_functions.h"
int main(void) {
  for (;;) {
    yield();
    for (int i = 0; i < 3; ++i) {
      double t = __ic10_load(i, "Temperature");
      if (t < 291) __ic10_store(i + 3, "On", 1);
      if (t > 295) __ic10_store(i + 3, "On", 0);
    }
  }
}
```

There is no variable for the state of a heater: it stays as it is between the two limits, so nothing has to be remembered. With an array for the states the same loop took 29 lines, more than without the loop. **Arrays are expensive, devices remember for free.**

In Swift the port is `Device(port: i)`.

## 3. Use one command for many devices

If all heaters do the same, write to all of them at once. This takes 9 lines for any number of heaters and only one port:

```c
#include "ic10.h"
int main(void) {
  for (;;) {
    yield();
    double t = load(d0, Temperature);
    if (t < 291) store_batch("StructureWallHeater", On, 1);
    if (t > 295) store_batch("StructureWallHeater", On, 0);
  }
}
```

## 4. Choose the right numbers

- **Counters:** `int` or `double`, not `unsigned`. A small program with a counter took 12 lines with `unsigned` and 7 with `int`.
- **In Swift:** `Double`. It has no checks for overflow. A counter of openings of a door took 13 lines with `Int` and 10 with `Double`. Whole numbers are exact in it up to 2^53.

## 5. Flags of the compiler

- `-Os` usually gives the shortest program. `-Oz` was never shorter for the programs of this guide.
- `-ffinite-math-only` tells the compiler that no calculation gives NaN. The loop from step 2 went from 14 lines to 12, the program from step 3 from 9 to 7. Do not use it if the program relies on NaN, such as an average of no devices or a label that may be missing.
- `-mllvm -ic10-fast-minmax` uses the instructions `min`, `max` and `clamp` everywhere. Without it the compiler does so only where the result is always the same. The flag changes the result if one of the numbers is NaN, and perhaps the sign of a zero. For `swiftc.py` and `build.py` it is `--fast-minmax`. The advanced furnace in `examples/swift` went from 125 lines to 121.

  | | Lines without the flag | with it |
  |---|---|---|
  | `a < b ? a : b` | 2 | 1 |
  | `x > 100 ? 100 : x` | 1 | 1 |
  | `x < 0 ? 0 : x > 100 ? 100 : x` | 3 | 1 |
  | `x < 1 ? 1 : x > 100 ? 100 : x` | 1 | 1 |
  | `__builtin_fmin(__builtin_fmax(x, 0), 100)` | 3 | 1 |
  | `__builtin_fmin(a, b)` | 5 | 1 |

- `--unchecked` of `swiftc.py` removes the checks of Swift. It does not always help: without the check the compiler may have to keep the number within 32 bits, which takes lines as well. Of three small programs with counters none became shorter, and one became longer by 2 lines. Try `Double` first.

## 6. Leave something out

Displays, statistics and optional devices are the first candidates. `is_connected` alone takes a line for each device.

## 7. Take a second chip

If nothing helps, let one chip decide and another one do it: [Several chips](several-chips.md). For a value with three fields, publishing takes about 5 lines and reading about 7.

## Memory

The chip has 512 cells for arrays, for variables that found no register and for calls. Addresses are counted as in C, so a `double` takes 8 cells and an `int` 4: there is room for about 64 `double` or 128 `int`. `char` and `short` save space in arrays.

If the data does not fit, the compiler warns with the number of cells. Calls use the same memory, and nothing warns if they need too much at run time.
