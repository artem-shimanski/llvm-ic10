/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* Access to devices by plain functions, for languages that cannot use the
 * macros of ic10.h: Swift, Rust, Zig. From C both work.
 *
 * On the chip the functions have no body. The IC10 target replaces each call
 * by one instruction:
 *
 *     __ic10_load(0, "Temperature")        ->  l r0 d0 Temperature
 *     __ic10_store(1, "On", 1)             ->  s d1 On 1
 *
 * Every `const char *` has to be known at compile time: it becomes a part of
 * the instruction. The compiler has no list of names, so any name that the game
 * knows works and a misspelled one is found only when the program runs. A `type`
 * consists of letters and digits only.
 *
 * In a native build sdk/runtime.c implements them with virtual devices. */
#ifndef IC10_FUNCTIONS_H
#define IC10_FUNCTIONS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Devices on ports. `port` is 0..5 for d0..d5 and IC10_DB for db. A port that is
 * chosen at run time becomes dr0 and cannot be IC10_DB. */

enum {
  /// The housing of the chip as a port.
  IC10_DB = -1
};
/// Reads a value of a device: `l r0 d0 Temperature`. Nothing on the port stops the
/// chip.
double __ic10_load(int port, const char *type);
/// Writes a value of a device: `s d1 On 1`.
void __ic10_store(int port, const char *type, double value);
/// Reads a value of a slot, from 0: `ls r0 d0 1 Quantity`.
double __ic10_load_slot(int port, int slot, const char *type);
/// Writes a value of a slot: `ss d0 1 Lock 1`.
void __ic10_store_slot(int port, int slot, const char *type, double value);
/// 1 if something is on the port, otherwise 0: `sdse r0 d0`.
double __ic10_is_connected(int port);

/* The same with the number of a logic type, for a choice at run time. The
 * numbers are in guide/devices.md. */

/// Reads the value with this number: `l r0 d0 r1`.
double __ic10_load_type(int port, int type);
/// Writes the value with this number: `s d0 r1 r0`.
void __ic10_store_type(int port, int type, double value);

/// Reads a value of the device with this ReferenceId. Without it the chip stops.
double __ic10_load_id(double id, const char *type);
/// Writes a value of the device with this ReferenceId.
void __ic10_store_id(double id, const char *type, double value);

/* All devices of a kind. `prefab` and `name` are hashes, see __ic10_hash. `mode` is
 * "Average", "Sum", "Minimum", "Maximum" or "Count". Without any devices the
 * average is NaN, the maximum minus infinity and the others 0. */

/// Reads all devices of a kind: `lb r0 HASH("StructureBattery") Charge Sum`.
double __ic10_load_batch(double prefab, const char *type, const char *mode);
/// Writes to all devices of a kind: `sb HASH("StructureWallLight") On 1`.
void __ic10_store_batch(double prefab, const char *type, double value);
/// Reads those with a label: `lbn`. "Count" ignores the label, as the game does.
double __ic10_load_batch_named(double prefab, double name, const char *type,
                               const char *mode);
/// Writes to those with a label: `sbn`.
void __ic10_store_batch_named(double prefab, double name, const char *type,
                              double value);
/// Reads the same slot of all devices of a kind: `lbs`.
double __ic10_load_batch_slot(double prefab, int slot, const char *type,
                              const char *mode);

/// HASH("text"), the number that the game uses for a name. As an argument of the
/// functions above it takes no line. Only ASCII characters, no quotation marks.
double __ic10_hash(const char *text);

/* Several chips. A chip publishes one structure of numbers in its own stack,
 * other chips read it from there. `value` and `out` point to a local variable
 * of the type of that structure: on the chip the compiler takes the fields from
 * its declaration and ignores `size` and `type`, the simulator needs them.
 *
 * The result of the other two is 0, and *out has no value, if there is no chip
 * or if it has not published a value of this type. A device without a chip stops
 * the program. ic10_chips.h has macros and classes for all of this. */

/// Makes *value readable for other chips, all of it at once.
void __ic10_publish(const void *value, int size, const char *type);
/// Reads what the chip whose housing is on the port has published.
int __ic10_fetch(int port, void *out, int size, const char *type);
/// The same for the ReferenceId of a housing. 0 or less stands for no chip.
int __ic10_fetch_id(double id, void *out, int size, const char *type);

/// Waits for the next tick.
void __ic10_yield(void);
/// Waits for some seconds.
void __ic10_sleep(double seconds);
/// A random number from 0 to 1, without 1.
double __ic10_random(void);

#ifdef __cplusplus
}
#endif
#endif
