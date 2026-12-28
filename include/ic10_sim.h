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
 * program stops, as in the game, when it reads a value that has not been set. */
#ifndef IC10_SIM_H
#define IC10_SIM_H

#define SIM_TICK_SECONDS 0.5

typedef struct sim_device sim_device;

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

#define SIMULATION                                                             \
  static void sim_block(void);                                                 \
  __attribute__((constructor)) static void sim_block_register(void) {          \
    sim_register_block(sim_block);                                             \
  }                                                                            \
  static void sim_block(void)

/* `device` is a port or a result of sim_add. */
#define sim_set(device, type, value) sim_set_value(device, -1, #type, value)
#define sim_get(device, type) sim_get_value(device, -1, #type)
#define sim_set_slot(device, slot, type, value)                                \
  sim_set_value(device, slot, #type, value)
#define sim_get_slot(device, slot, type) sim_get_value(device, slot, #type)

/* Puts one more device on the data network. `prefab` is a name such as
 * "StructureSolarPanel"; `name` is the label, 0 if there is none. In a
 * SIMULATION block do it once: if (sim_ticks() == 0) ... */
sim_device *sim_add(const char *prefab, const char *name);
/* Puts a device of sim_add on a port. 0 leaves the port empty. */
void sim_connect(sim_device *port, sim_device *device);

int sim_ticks(void);   /* complete ticks since the start */
double sim_time(void); /* the same in seconds */

/* printf that disappears from the IC10 program. */
__attribute__((format(printf, 1, 2))) void sim_print(const char *format, ...);

/* Stop the run with an error if the condition is false. */
#define SIM_CHECK(condition)                                                   \
  ((condition) ? (void)0 : sim_fail(__FILE__, __LINE__, "%s", #condition))
#define SIM_CHECK_NEAR(a, b, tolerance)                                        \
  sim_check_near(__FILE__, __LINE__, #a, (a), (b), (tolerance))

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
#define SCENARIO(id)                                                           \
  static void id(void);                                                        \
  __attribute__((constructor)) static void sim_register_##id(void) {           \
    sim_register(#id, id);                                                     \
  }                                                                            \
  static void id(void)

/* One tick: the chip continues until its next yield or sleep. A program that
 * begins with yield() does nothing else in its first tick. */
void sim_tick(void);
void sim_run(int ticks);

double sim_hash(const char *text); /* HASH("text") */

/* A failed check of a language without printf. */
__attribute__((noreturn)) void sim_stop(const char *file, int line,
                                        const char *message);

/* Used by the macros. */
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
