/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* A small world of virtual devices around one IC10 program.
 *
 * ic10.h includes this file. The usual way is a block in the program itself:
 *
 *     #include "ic10.h"
 *
 *     SIMULATION {
 *       static double room = 280;
 *       room += sim_get(d1, On) ? 0.5 : -0.2;
 *       sim_set(d0, Temperature, room);
 *     }
 *
 *     int main(void) { ... }
 *
 * The block runs before every tick of the chip. In a build for IC10 it has to
 * compile, but nothing of it gets into the program.
 *
 * The devices on d0..d5 and db exist from the start, and a value that nobody
 * has set reads as 0. sim_add makes other devices; those are strict: the
 * program stops, as in the game, when it reads a value that has not been set.
 *
 * guide/simulation.md explains all of this step by step. */
#ifndef IC10_SIM_H
#define IC10_SIM_H

/// The length of a tick.
#define SIM_TICK_SECONDS 0.5

/// A device of the simulated world: a port or a result of sim_add.
typedef struct sim_device sim_device;
/// A chip of a project, from sim_add_chip.
typedef struct sim_chip sim_chip;

#ifdef __ic10__

/* An unused static function is dropped, together with its static variables. */
#define SIMULATION static __attribute__((unused)) void sim_block(void)

#define sim_set(device, type, value) ((void)(value))
#define sim_get(device, type) 0.0
#define sim_set_slot(device, slot, type, value) ((void)(slot), (void)(value))
#define sim_get_slot(device, slot, type) ((void)(slot), 0.0)
#define sim_add(prefab, name) ((sim_device *)0)
#define sim_connect(port, device) ((void)(device))
/* Only for the compiler to check the call: nothing defines it. */
__attribute__((format(printf, 1, 2))) void sim_print(const char *format, ...);
#define sim_ticks() 0
#define sim_time() 0.0
#define SIM_CHECK(condition) ((void)(condition))
#define SIM_CHECK_NEAR(a, b, tolerance) ((void)(a), (void)(b))

#else

#ifdef __cplusplus
extern "C" {
#endif

/* The ports, for the functions below. Names of ports and logic types are
 * written as in load and store: sim_set(d0, Temperature, 280). */
extern sim_device *const d0, *const d1, *const d2, *const d3, *const d4,
    *const d5, *const db;

/// The world around the chip. The block runs before every tick. Keep its state in
/// static variables. A program has at most one, and there is none in a build for
/// IC10.
#define SIMULATION                                                             \
  static void sim_block(void);                                                 \
  __attribute__((constructor)) static void sim_block_register(void) {          \
    sim_register_block(sim_block);                                             \
  }                                                                            \
  static void sim_block(void)

/// Sets a value that the program will read: sim_set(d0, Temperature, 290). `device`
/// is a port or a result of sim_add.
#define sim_set(device, type, value) sim_set_value(device, -1, #type, value)
/// A value that the program has written, or one from sim_set: sim_get(d1, On).
#define sim_get(device, type) sim_get_value(device, -1, #type)
/// The same for a slot: sim_set_slot(d0, 1, Quantity, 50).
#define sim_set_slot(device, slot, type, value)                                \
  sim_set_value(device, slot, #type, value)
/// The same for a slot: sim_get_slot(d0, 1, Lock).
#define sim_get_slot(device, slot, type) sim_get_value(device, slot, #type)

/// Puts one more device on the data network. `prefab` is a name such as
/// "StructureSolarPanel"; `name` is the label, 0 if there is none. In a SIMULATION
/// block do it once: if (sim_ticks() == 0) ...
///
/// The run stops when the program reads a value of it that nobody has set.
sim_device *sim_add(const char *prefab, const char *name);
/// Puts a device of sim_add on a port: sim_connect(d3, battery). 0 leaves the port
/// empty. In a project the ports come from sim_port.
void sim_connect(sim_device *port, sim_device *device);

/// Complete ticks since the start.
int sim_ticks(void);
/// The same in seconds.
double sim_time(void);

/// printf for the console. It disappears from the IC10 program.
__attribute__((format(printf, 1, 2))) void sim_print(const char *format, ...);

/// Stops the run with an error if the condition is false.
#define SIM_CHECK(condition)                                                   \
  ((condition) ? (void)0 : sim_fail(__FILE__, __LINE__, "%s", #condition))
/// Stops the run with an error if a and b differ by more than the tolerance.
#define SIM_CHECK_NEAR(a, b, tolerance)                                        \
  sim_check_near(__FILE__, __LINE__, #a, (a), (b), (tolerance))

/* ---- Several chips ----
 *
 * The main of a project, in a file of its own, plays the world around all of
 * its chips. This file does not get into the programs.
 *
 *     int main(void) {
 *       sim_chip *a = sim_add_chip("Recipes", recipes);
 *       sim_chip *b = sim_add_chip("Dosing", dosing);
 *       sim_connect(sim_port(b, d5), sim_port(a, db));
 *       SIM_RUN(400) {
 *         sim_set(sim_port(b, d0), Pressure, 100 + sim_ticks());
 *       }
 *     }
 *
 * Every chip has its own ports and a housing with its name as the label. All
 * devices are in one network. Within a tick the chips run one after another, in
 * an order that changes, so a value takes 0 or 1 ticks to get to another chip. */

/// Adds a chip, before the first tick. `name` is the label of its housing,
/// `program` the name of a CHIP. In C++ also sim_add_chip<Dosing>("Dosing").
#define sim_add_chip(name, program) sim_start_function(name, #program, program)
/// A port of one of the chips, for sim_set, sim_get and sim_connect:
/// sim_port(chip, d0). db is its housing.
sim_device *sim_port(sim_chip *chip, sim_device *port);
/// Runs all chips: SIM_RUN(400) { ... }. The body is the world and runs before every
/// tick. The option --ticks changes the number.
#define SIM_RUN(ticks)                                                         \
  for (int sim_left = sim_length(ticks); sim_left-- > 0; sim_tick())

/* ---- Several cases for one program, in a file of their own ----
 *
 *     #include "ic10_sim.h"
 *
 *     SCENARIO(heats_a_cold_room) {
 *       sim_set(d0, Temperature, 280);
 *       sim_run(2);
 *       SIM_CHECK(sim_get(d1, On) == 1);
 *     }
 *
 * Every scenario starts with a fresh chip and fresh devices and moves the time
 * itself. The SIMULATION block of the program does not run. */
/// One case with a name of its own: SCENARIO(heats_a_cold_room) { ... }.
#define SCENARIO(id)                                                           \
  static void id(void);                                                        \
  __attribute__((constructor)) static void sim_register_##id(void) {           \
    sim_register(#id, id);                                                     \
  }                                                                            \
  static void id(void)

/// One tick: the chip continues until its next yield or sleep. A program that
/// begins with yield() does nothing else in its first tick. Only for SCENARIO.
void sim_tick(void);
/// Several ticks. Only for SCENARIO.
void sim_run(int ticks);

/// HASH("text"), to compare with values that hold a hash.
double sim_hash(const char *text);

/// Stops the run with a message, for languages without printf.
__attribute__((noreturn)) void sim_stop(const char *file, int line,
                                        const char *message);

/* Used by the macros. */
sim_chip *sim_start_function(const char *name, const char *program,
                             void (*run)(void));
/* `housing` is the prefab, 0 for the usual one. */
sim_chip *sim_start_chip(const char *name, const char *program,
                         const char *housing, void (*run)(void *),
                         void *context);
int sim_length(int ticks);
void sim_set_value(sim_device *device, int slot, const char *type,
                   double value);
double sim_get_value(sim_device *device, int slot, const char *type);
void sim_register_block(void (*run)(void));
void sim_register(const char *name, void (*run)(void));
void sim_check_near(const char *file, int line, const char *text, double a,
                    double b, double tolerance);
__attribute__((noreturn, format(printf, 3, 4))) void
sim_fail(const char *file, int line, const char *format, ...);

#ifdef __cplusplus
}
#endif

#endif /* __ic10__ */
#endif
