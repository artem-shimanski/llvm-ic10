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
 * knows works and a misspelled one is found only when the program runs.
 *
 * In a native build sdk/runtime.c implements them with virtual devices. */
#ifndef IC10_FUNCTIONS_H
#define IC10_FUNCTIONS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Devices on ports: 0..5 for d0..d5, IC10_DB for db. A port that is chosen at
 * run time becomes dr0 and cannot be IC10_DB. */
enum { IC10_DB = -1 };
double __ic10_load(int port, const char *type);
void __ic10_store(int port, const char *type, double value);
double __ic10_load_slot(int port, int slot, const char *type);
void __ic10_store_slot(int port, int slot, const char *type, double value);
double __ic10_is_connected(int port);

/* The same with the number of a logic type, for a choice at run time. The
 * numbers are in README.md. */
double __ic10_load_type(int port, int type);
void __ic10_store_type(int port, int type, double value);

/* Devices by ReferenceId. */
double __ic10_load_id(double id, const char *type);
void __ic10_store_id(double id, const char *type, double value);

/* All devices of a kind. `prefab` and `name` are hashes, `mode` is "Average",
 * "Sum", "Minimum", "Maximum" or "Count". */
double __ic10_load_batch(double prefab, const char *type, const char *mode);
void __ic10_store_batch(double prefab, const char *type, double value);
double __ic10_load_batch_named(double prefab, double name, const char *type,
                               const char *mode);
void __ic10_store_batch_named(double prefab, double name, const char *type,
                              double value);
double __ic10_load_batch_slot(double prefab, int slot, const char *type,
                              const char *mode);

/* HASH("text"). As an argument of the functions above it takes no line. */
double __ic10_hash(const char *text);

void __ic10_yield(void);
void __ic10_sleep(double seconds);
double __ic10_random(void); /* [0, 1) */

#ifdef __cplusplus
}
#endif
#endif
