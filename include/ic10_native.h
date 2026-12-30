/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* The macros of ic10.h for a native (x86, ARM) build. Do not include directly.
 *
 * Every access goes to the virtual devices of ic10_sim.h. Include standard
 * headers before ic10.h: it defines macros such as sleep and random, on the chip
 * as well. */
#ifndef IC10_NATIVE_H
#define IC10_NATIVE_H

#ifdef __cplusplus
extern "C" {
#endif
double ic10_load(const char *file, int line, const char *port, double slot,
                 const char *type);
void ic10_store(const char *file, int line, const char *port, double slot,
                const char *type, double value);
double ic10_load_id(const char *file, int line, double id, const char *type);
void ic10_store_id(const char *file, int line, double id, const char *type,
                   double value);
double ic10_is_connected(const char *file, int line, const char *port);
/* `name` is null when the command does not select by name. */
double ic10_load_batch(const char *file, int line, double prefab,
                       const char *name, double slot, const char *type,
                       const char *mode);
void ic10_store_batch(const char *file, int line, double prefab,
                      const char *name, const char *type, double value);
void ic10_yield(void);
void ic10_sleep(double seconds);
double ic10_random(void);
double ic10_hash(const char *text);
void ic10_unsupported(const char *file, int line, const char *text);
#ifdef __cplusplus
}
#endif

/* The program under test keeps its main. Only the symbol is renamed, because
 * the real entry point belongs to the simulator. */
#define IC10_STRING_(x) #x
#define IC10_STRING(x) IC10_STRING_(x)
/* In a project main is the simulation, and the chips have other names. */
#if !defined(IC10_RUNTIME) && !defined(IC10_PROJECT)
int main(void) __asm__(IC10_STRING(__USER_LABEL_PREFIX__) "ic10_main");
#endif

#define IC10_AT __FILE__, __LINE__
#define IC10_NO_SLOT (-1.0)

/* The chip has no other assembly to offer here. */
#define ic10_line(text) ic10_unsupported(IC10_AT, text)

#define load(dev, type) ic10_load(IC10_AT, #dev, IC10_NO_SLOT, #type)
#define store(dev, type, value)                                                \
  ic10_store(IC10_AT, #dev, IC10_NO_SLOT, #type, (double)(value))
#define load_slot(dev, slot, type)                                             \
  ic10_load(IC10_AT, #dev, (double)(slot), #type)
#define store_slot(dev, slot, type, value)                                     \
  ic10_store(IC10_AT, #dev, (double)(slot), #type, (double)(value))
#define is_connected(dev) ic10_is_connected(IC10_AT, #dev)

#define load_id(id, type) ic10_load_id(IC10_AT, (double)(id), #type)
#define store_id(id, type, value)                                              \
  ic10_store_id(IC10_AT, (double)(id), #type, (double)(value))

#define load_batch(prefab, type, mode)                                         \
  ic10_load_batch(IC10_AT, ic10_hash("" prefab ""), 0, IC10_NO_SLOT, #type,    \
                  #mode)
#define store_batch(prefab, type, value)                                       \
  ic10_store_batch(IC10_AT, ic10_hash("" prefab ""), 0, #type,                 \
                   (double)(value))
#define load_batch_named(prefab, name, type, mode)                             \
  ic10_load_batch(IC10_AT, ic10_hash("" prefab ""), "" name "", IC10_NO_SLOT,  \
                  #type, #mode)
#define store_batch_named(prefab, name, type, value)                           \
  ic10_store_batch(IC10_AT, ic10_hash("" prefab ""), "" name "", #type,        \
                   (double)(value))
#define load_named(prefab, name, type)                                         \
  load_batch_named(prefab, name, type, Average)
#define store_named(prefab, name, type, value)                                 \
  store_batch_named(prefab, name, type, value)
#define load_batch_slot(prefab, slot, type, mode)                              \
  ic10_load_batch(IC10_AT, ic10_hash("" prefab ""), 0, (double)(slot), #type,  \
                  #mode)
#define load_batch_hash(hash, type, mode)                                      \
  ic10_load_batch(IC10_AT, (double)(hash), 0, IC10_NO_SLOT, #type, #mode)
#define store_batch_hash(hash, type, value)                                    \
  ic10_store_batch(IC10_AT, (double)(hash), 0, #type, (double)(value))

#define hash(text) ic10_hash("" text "")

#define yield() ic10_yield()
#define sleep(seconds) ic10_sleep((double)(seconds))
#define random() ic10_random()

#endif
