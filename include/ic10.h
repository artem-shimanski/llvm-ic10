/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* Access to devices from C and C++ for the IC10 target.
 *
 * Device ports (d0..d5, db), logic types (Temperature), slot types and batch
 * modes (Average) are pasted into the instruction as written, so any name that
 * the game knows works without changes here. Do not #define those names.
 *
 *     double t = load(d0, Temperature);
 *     store(d1, On, t < 293.15);
 *     double p = load_batch("StructureSolarPanel", Charge, Average);
 *
 * Ports, types and modes are bare words, `prefab` and `name` are string literals:
 * none of them can be a variable. To choose a port at run time see
 * ic10_functions.h. Values are double; int and bool are converted.
 *
 * Reading or writing a port with nothing on it stops the chip, and so does a value
 * that the device does not have. The compiler does not notice a misspelled name.
 * More in guide/devices.md. */
#ifndef IC10_H
#define IC10_H

/* SIMULATION and the sim_ functions. They leave nothing in an IC10 program. */
#include "ic10_sim.h"

/* publish, receive, CHIP, and in C++ Chip and Link. */
#include "ic10_chips.h"

/* For any other target the same macros work on virtual devices: see sdk/. */
#ifndef __ic10__
#include "ic10_native.h"
#else

/* Internal. A value operand: a register or, when it is known at compile time, a
 * number. */
#define IC10_VALUE(x) "rF"((double)(x))

#define IC10_GET(text, ...)                                                    \
  __extension__({                                                              \
    double ic10_result;                                                        \
    __asm__ volatile(text : "=r"(ic10_result) : __VA_ARGS__);                  \
    ic10_result;                                                               \
  })
#define IC10_DO(text, ...) __asm__ volatile(text : : __VA_ARGS__)

/// One line of IC10 as written, without operands: ic10_line("hcf"). It works only
/// on the chip and stops the simulator.
#define ic10_line(text) __asm__ volatile(text)

/* Devices on ports. */
/// Reads a value of a device on a port: load(d0, Temperature).
#define load(dev, type) IC10_GET("l %0 " #dev " " #type)
/// Writes a value of a device on a port: store(d1, On, 1).
#define store(dev, type, value)                                                \
  IC10_DO("s " #dev " " #type " %0", IC10_VALUE(value))
/// Reads a value of a slot: load_slot(d0, 1, Quantity). Slots are counted from 0,
/// and the number may be computed at run time.
#define load_slot(dev, slot, type)                                             \
  IC10_GET("ls %0 " #dev " %1 " #type, IC10_VALUE(slot))
/// Writes a value of a slot: store_slot(d0, 1, Lock, 1).
#define store_slot(dev, slot, type, value)                                     \
  IC10_DO("ss " #dev " %0 " #type " %1", IC10_VALUE(slot), IC10_VALUE(value))
/// 1 if something is on the port, otherwise 0. Ask it before access to a device that
/// is optional.
#define is_connected(dev) IC10_GET("sdse %0 " #dev)

/* One device by its ReferenceId, the number that is different for every device. */
/// Reads a value: load_id(id, Temperature). Without such a device the chip stops.
#define load_id(id, type) IC10_GET("l %0 %1 " #type, IC10_VALUE(id))
/// Writes a value: store_id(id, On, 1).
#define store_id(id, type, value)                                              \
  IC10_DO("s %0 " #type " %1", IC10_VALUE(id), IC10_VALUE(value))

/* All devices of a kind on the network, with one instruction. `prefab` is the kind
 * as the Stationpedia writes it, `name` the label. The game computes their hashes.
 *
 * `mode` makes one number of many: Average, Sum, Minimum, Maximum or Count.
 * Without any devices Average is NaN, Maximum minus infinity and the others 0. */
/// Reads all devices of a kind: load_batch("StructureBattery", Charge, Sum).
#define load_batch(prefab, type, mode)                                         \
  IC10_GET("lb %0 HASH(\"" prefab "\") " #type " " #mode)
/// Writes to all devices of a kind: store_batch("StructureWallLight", On, 1).
#define store_batch(prefab, type, value)                                       \
  IC10_DO("sb HASH(\"" prefab "\") " #type " %0", IC10_VALUE(value))
/// Reads those with a label: load_batch_named("StructureBattery", "Main", Ratio,
/// Minimum). Count ignores the label: a bug of the game that the simulator repeats.
#define load_batch_named(prefab, name, type, mode)                             \
  IC10_GET("lbn %0 HASH(\"" prefab "\") HASH(\"" name "\") " #type " " #mode)
/// Writes to those with a label.
#define store_batch_named(prefab, name, type, value)                           \
  IC10_DO("sbn HASH(\"" prefab "\") HASH(\"" name "\") " #type " %0",          \
          IC10_VALUE(value))
/// Reads the same slot of all devices of a kind:
/// load_batch_slot("StructureBatteryCharger", 0, Charge, Sum).
#define load_batch_slot(prefab, slot, type, mode)                              \
  IC10_GET("lbs %0 HASH(\"" prefab "\") %1 " #type " " #mode, IC10_VALUE(slot))

/// Reads one device by its label, without a port:
/// load_named("StructureVolumePump", "Hot Pump", On). NaN without such a device,
/// the average if there are several.
#define load_named(prefab, name, type)                                         \
  load_batch_named(prefab, name, type, Average)
/// Writes to a device by its label. Without such a device nothing happens, and with
/// several all of them are written.
#define store_named(prefab, name, type, value)                                 \
  store_batch_named(prefab, name, type, value)

/// load_batch for a kind that is known only at run time, such as
/// load(d2, PrefabHash): any device of the kind on d2 tells which one that is.
#define load_batch_hash(hash, type, mode)                                      \
  IC10_GET("lb %0 %1 " #type " " #mode, IC10_VALUE(hash))
/// store_batch for a kind that is known only at run time.
#define store_batch_hash(hash, type, value)                                    \
  IC10_DO("sb %0 " #type " %1", IC10_VALUE(hash), IC10_VALUE(value))

/// The number that the game uses for a name, to compare with OccupantHash and the
/// like: load_slot(d0, 0, OccupantHash) == hash("ItemIronOre").
#define hash(text) IC10_GET("move %0 HASH(\"" text "\")")

/// Waits for the next tick, half a second later. Put it into every endless loop: a
/// program that never yields is suspended after 128 lines per tick, wherever it is.
#define yield() __asm__ volatile("yield")
/// Waits for some seconds. The program does nothing in this time. The simulator
/// rounds up to whole ticks.
#define sleep(seconds) IC10_DO("sleep %0", IC10_VALUE(seconds))
/// A random number from 0 to 1, without 1. The simulator gives the same numbers in
/// every run.
#define random() IC10_GET("rand %0")

#endif /* __ic10__ */
#endif
