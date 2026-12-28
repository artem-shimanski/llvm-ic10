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
 */
#ifndef IC10_H
#define IC10_H

/* SIMULATION and the sim_ functions. They leave nothing in an IC10 program. */
#include "ic10_sim.h"

/* For any other target the same macros work on virtual devices: see sdk/. */
#ifndef __ic10__
#include "ic10_native.h"
#else

/* A value operand: a register or, when it is known at compile time, a number. */
#define IC10_VALUE(x) "rF"((double)(x))

#define IC10_GET(text, ...)                                                    \
  __extension__({                                                              \
    double ic10_result;                                                        \
    __asm__ volatile(text : "=r"(ic10_result) : __VA_ARGS__);                  \
    ic10_result;                                                               \
  })
#define IC10_DO(text, ...) __asm__ volatile(text : : __VA_ARGS__)

/* One line of assembly without operands. */
#define ic10_line(text) __asm__ volatile(text)

/* Devices on ports. */
#define load(dev, type) IC10_GET("l %0 " #dev " " #type)
#define store(dev, type, value)                                                \
  IC10_DO("s " #dev " " #type " %0", IC10_VALUE(value))
#define load_slot(dev, slot, type)                                             \
  IC10_GET("ls %0 " #dev " %1 " #type, IC10_VALUE(slot))
#define store_slot(dev, slot, type, value)                                     \
  IC10_DO("ss " #dev " %0 " #type " %1", IC10_VALUE(slot), IC10_VALUE(value))
#define is_connected(dev) IC10_GET("sdse %0 " #dev)

/* Devices by ReferenceId. */
#define load_id(id, type) IC10_GET("l %0 %1 " #type, IC10_VALUE(id))
#define store_id(id, type, value)                                              \
  IC10_DO("s %0 " #type " %1", IC10_VALUE(id), IC10_VALUE(value))

/* All devices of a kind on the network. `prefab` and `name` are string
 * literals: the game computes their hashes. */
#define load_batch(prefab, type, mode)                                         \
  IC10_GET("lb %0 HASH(\"" prefab "\") " #type " " #mode)
#define store_batch(prefab, type, value)                                       \
  IC10_DO("sb HASH(\"" prefab "\") " #type " %0", IC10_VALUE(value))
#define load_batch_named(prefab, name, type, mode)                             \
  IC10_GET("lbn %0 HASH(\"" prefab "\") HASH(\"" name "\") " #type " " #mode)
#define store_batch_named(prefab, name, type, value)                           \
  IC10_DO("sbn HASH(\"" prefab "\") HASH(\"" name "\") " #type " %0",          \
          IC10_VALUE(value))
#define load_batch_slot(prefab, slot, type, mode)                              \
  IC10_GET("lbs %0 HASH(\"" prefab "\") %1 " #type " " #mode, IC10_VALUE(slot))

/* The same for a kind that is known only at run time, such as
 * load(d2, PrefabHash). */
#define load_batch_hash(hash, type, mode)                                      \
  IC10_GET("lb %0 %1 " #type " " #mode, IC10_VALUE(hash))
#define store_batch_hash(hash, type, value)                                    \
  IC10_DO("sb %0 " #type " %1", IC10_VALUE(hash), IC10_VALUE(value))

/* The hash of a string literal as a value, to compare with OccupantHash. */
#define hash(text) IC10_GET("move %0 HASH(\"" text "\")")

/* Time. A program that never yields is suspended after 128 lines per tick. */
#define yield() __asm__ volatile("yield")
#define sleep(seconds) IC10_DO("sleep %0", IC10_VALUE(seconds))

#define random() IC10_GET("rand %0") /* [0, 1) */

#endif /* __ic10__ */
#endif
