/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* Several chips that work together. ic10.h includes this file.
 *
 * A chip publishes one structure of numbers, and other chips read it:
 *
 *     typedef struct { double temperature, pressure; } Target;
 *
 *     CHIP(recipes) {
 *       for (;;) {
 *         yield();
 *         publish((Target){750, 23600});
 *       }
 *     }
 *
 *     CHIP(dosing) {
 *       for (;;) {
 *         yield();
 *         Target target;
 *         if (receive(d5, &target))
 *           store(d1, On, load(d0, Temperature) < target.temperature);
 *       }
 *     }
 *
 * A folder with such files is a project: sdk/build.py makes a program of every
 * CHIP in it, and its main, in a file of its own, is a simulation of all of them,
 * see ic10_sim.h and guide/several-chips.md.
 *
 * Reading the stack of another chip has been tested in the emulator only, not in
 * the game. */
#ifndef IC10_CHIPS_H
#define IC10_CHIPS_H

#include "ic10_functions.h"

#ifdef __cplusplus
/// The program of a chip, as a function: CHIP(dosing) { ... }. It has to loop
/// forever. CHIP(dosing); declares it for the main of the project.
#define CHIP(name) extern "C" void name(void)
#else
/// The program of a chip, as a function: CHIP(dosing) { ... }. It has to loop
/// forever. CHIP(dosing); declares it for the main of the project.
#define CHIP(name) void name(void)
#endif

/// The prefab of an ordinary housing. The other one is
/// StructureCircuitHousingCompact.
#define IC10_HOUSING "StructureCircuitHousing"

/// Makes a value readable for other chips, all of it at once. It replaces the
/// previous one: publish((Target){750, 23600}).
///
/// The value is a number or a structure of numbers, without pointers. A chip has
/// one type of value. Every call takes lines of its own, about two and one for each
/// field, so call it in one place of the loop.
#define publish(...)                                                           \
  __extension__({                                                              \
    __typeof__(__VA_ARGS__) ic10_value = __VA_ARGS__;                          \
    __ic10_publish(&ic10_value, sizeof ic10_value, IC10_TYPE(ic10_value));     \
  })

/// Reads what another chip has published into *out: receive(d5, &target). `dev` is
/// the port with its housing.
///
/// The result is 0, and *out stays as it is, if nothing is on the port, or the chip
/// has not published anything yet or something of another type. A chip without power
/// keeps its last value.
#define receive(dev, out)                                                      \
  IC10_RECEIVE(__ic10_fetch(IC10_PORT_##dev, IC10_FETCHED), out)
/// The same for an ordinary housing with this label anywhere on the network:
/// receive_named("Recipes", &target).
#define receive_named(name, out) receive_named_in(IC10_HOUSING, name, out)
/// The same for another kind of housing:
/// receive_named_in("StructureCircuitHousingCompact", "Recipes", &target).
#define receive_named_in(prefab, name, out)                                    \
  IC10_RECEIVE(                                                                \
      __ic10_fetch_id(__ic10_load_batch_named(__ic10_hash(prefab),             \
                                              __ic10_hash(name),               \
                                              "ReferenceId", "Maximum"),       \
                      IC10_FETCHED),                                           \
      out)

/* Internal, up to the classes. */
#define IC10_RECEIVE(fetch, out)                                               \
  __extension__({                                                              \
    __typeof__(*(out)) ic10_value;                                             \
    int ic10_found = fetch;                                                    \
    if (ic10_found)                                                            \
      *(out) = ic10_value;                                                     \
    ic10_found;                                                                \
  })
#define IC10_FETCHED                                                           \
  &ic10_value, sizeof ic10_value, IC10_TYPE(ic10_value)

#define IC10_PORT_d0 0
#define IC10_PORT_d1 1
#define IC10_PORT_d2 2
#define IC10_PORT_d3 3
#define IC10_PORT_d4 4
#define IC10_PORT_d5 5

/* The simulator tells types apart by their names, the compiler by itself. */
#if defined(__ic10__)
#define IC10_TYPE(value) ""
#elif defined(__cplusplus)
template <typename T> const char *ic10_type_name(const T &) {
  return __PRETTY_FUNCTION__;
}
#define IC10_TYPE(value) ic10_type_name(value)
#else
/* C has no name for the type of a value. The place of its declaration is not
 * known either, so this is only its size. */
#define IC10_TYPE(value) "value"
#endif

#ifdef __cplusplus
/* C++: chips as classes.
 *
 *     struct Recipes : Chip {
 *       struct Output { double temperature, pressure; };
 *       void run() {
 *         for (;;) {
 *           yield();
 *           publish(Output{750, 23600});
 *         }
 *       }
 *     };
 *
 *     struct Dosing : Chip {
 *       Link<Recipes> recipes{5};           // or {"Recipes"}, by the label
 *       bool venting = false;
 *       void run() {
 *         for (;;) {
 *           yield();
 *           if (auto target = recipes.output())
 *             store(d1, On, load(d0, Temperature) < target->temperature);
 *         }
 *       }
 *     };
 */
/// The program of a chip as a class. Its variables are the members, with initial
/// values, `Output` is what it publishes, and `void run()` loops forever.
struct Chip {};

/// What Link::output gives: a value that may be missing. Use it like a pointer:
/// if (auto target = recipes.output()) ... target->temperature
template <typename T> class Received {
  T Value;
  bool Found;

public:
  Received(const T &Value, bool Found) : Value(Value), Found(Found) {}
  /// Whether there is a value.
  explicit operator bool() const { return Found; }
  /// The value. Only if there is one.
  const T &operator*() const { return Value; }
  /// A field of the value. Only if there is one.
  const T *operator->() const { return &Value; }
};

/// Another chip, whose class has a structure Output, to read what it publishes.
template <typename Source> class Link {
  int Port = -1;
  double Prefab = 0, Name = 0;

public:
  using Output = typename Source::Output;

  /// By the port with its housing, 0 to 5: Link<Recipes> recipes{5}.
  constexpr Link(int Port) : Port(Port) {}
  /// By the label of its housing: Link<Recipes> recipes{"Recipes"}. The second
  /// argument is the kind of the housing.
  __attribute__((always_inline))
  Link(const char *Name, const char *Prefab = IC10_HOUSING)
      : Prefab(__ic10_hash(Prefab)), Name(__ic10_hash(Name)) {}

  /// What the chip has published last. Every call reads again, but only the fields
  /// that the program uses take lines.
  __attribute__((always_inline)) Received<Output> output() const {
    Output Value;
    int Found =
        Port >= 0
            ? __ic10_fetch(Port, &Value, sizeof Value, IC10_TYPE(Value))
            : __ic10_fetch_id(__ic10_load_batch_named(
                                  Prefab, Name, "ReferenceId", "Maximum"),
                              &Value, sizeof Value, IC10_TYPE(Value));
    return Received<Output>(Value, Found);
  }
};

#ifndef __ic10__
template <typename T> void ic10_run_chip(void *) {
  T Program;
  Program.run();
}

/// Adds a chip to the simulation, for the main of a project:
/// sim_add_chip<Dosing>("Dosing"). `Name` is the label of its housing.
template <typename T>
sim_chip *(sim_add_chip)(const char *Name, const char *Housing = IC10_HOUSING) {
  /* ... [T = Dosing] or ... [with T = Dosing; ...] */
  const char *From = __builtin_strstr(__PRETTY_FUNCTION__, "T = ") + 4;
  char Program[128] = {};
  for (int I = 0; I < 127 && From[I] && !__builtin_strchr("];", From[I]); ++I)
    Program[I] = From[I];
  return sim_start_chip(Name, Program, Housing, ic10_run_chip<T>, nullptr);
}
#endif
#endif /* __cplusplus */
#endif
