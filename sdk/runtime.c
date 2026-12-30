/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* The simulator behind ic10_native.h and ic10_sim.h.
 *
 * Virtual devices live here. The program runs in one of two ways: natively, on
 * a thread that takes turns with the scenario, or as IC10 text in chip.py,
 * which asks for device access over a pipe. Both use the same devices.
 *
 * A project has several programs, which its main adds with sim_add_chip. They
 * run one after another within a tick, in an order that changes. */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#define IC10_RUNTIME
#include "ic10_functions.h"
#include "ic10_native.h"
#include "ic10_sim.h"

/* ic10_native.h is only needed for its prototypes. */
#undef load
#undef store
#undef hash
#undef yield
#undef sleep
#undef random

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define LINES_PER_TICK 128
#ifndef NATIVE_CPU_SECONDS
#define NATIVE_CPU_SECONDS 10
#endif

/* Package.swift cannot pass -ffp-contract=off. */
#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

extern int ic10_main(void);

/* ---- Devices ---- */

struct property {
  int slot; /* -1 for the device itself */
  char *type;
  double value;
  bool set; /* false: read, but never set */
};

struct sim_device {
  char *prefab, *name;
  sim_chip *chip; /* the chip in this housing */
  sim_chip *owner; /* a port or the housing of a chip in a project */
  int port;        /* with an owner: which one */
  bool lenient; /* made by the simulator: values that are not set read as 0 */
  double prefab_hash, name_hash, id;
  struct property *properties;
  int count;
  sim_device *next;
};

static sim_device *devices;
#define PORTS 7

struct sim_chip {
  const char *name;    /* null for the program that is not in a project */
  const char *program; /* the name of its type or function in the source */
  void (*run)(void *);
  void *context;
  sim_device *ports[PORTS]; /* d0..d5, db: the connected devices */
  /* What d0..d5 and db point to: only their addresses matter. */
  sim_device handles[PORTS];
  /* What it has published, in a native run. */
  void *value;
  int size;
  char *type;
  const char *file; /* the compiled program, null for the native run */
  FILE *to, *from;  /* chip.py */
  pthread_t thread;
  bool started;
  int operations;
  int most_lines;
  int sleeping; /* ticks to skip */
  bool returned, limit_reported;
};

/* The program that is not in a project. */
static sim_chip only;
sim_device *const d0 = &only.handles[0], *const d1 = &only.handles[1],
                  *const d2 = &only.handles[2], *const d3 = &only.handles[3],
                  *const d4 = &only.handles[4], *const d5 = &only.handles[5],
                  *const db = &only.handles[6];
static sim_chip **chips;
static int chip_count;
static sim_chip *current;  /* the chip that has its turn */
static sim_chip *log_chip; /* the last one in the open log line */
static const char *const port_names[PORTS] = {"d0", "d1", "d2", "d3",
                                              "d4", "d5", "db"};
static double next_id = 1001;
static int ticks;
static enum { QUIET, CHANGES, WRITES } log_level;
static bool line_open; /* the log line of this tick has no end yet */
static uint32_t random_state = 2463534242u;
static char error[600];

static bool fail(const char *format, ...) {
  va_list args;
  va_start(args, format);
  vsnprintf(error, sizeof error, format, args);
  va_end(args);
  return false;
}

static void *checked(void *p) {
  if (!p) {
    perror("out of memory");
    exit(2);
  }
  return p;
}

double sim_hash(const char *text) {
  uint32_t crc = 0xffffffffu;
  for (; *text; ++text) {
    crc ^= (unsigned char)*text;
    for (int i = 0; i < 8; ++i)
      crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0);
  }
  crc = ~crc;
  return crc < 0x80000000u ? (double)crc : (double)crc - 4294967296.0;
}

static int port_index(const char *port) {
  for (int i = 0; i < PORTS; ++i)
    if (!strcmp(port, port_names[i]))
      return i;
  return -1;
}

static void end_line(void) {
  if (line_open)
    printf("\n");
  line_open = false;
}

static struct property *find(sim_device *d, int slot, const char *type) {
  for (int i = 0; i < d->count; ++i)
    if (d->properties[i].slot == slot && !strcmp(d->properties[i].type, type))
      return &d->properties[i];
  return NULL;
}

static const char *describe(sim_device *d, int slot) {
  static char text[300];
  int n;
  if (d->owner && d->owner == current)
    n = snprintf(text, sizeof text, "%s", port_names[d->port]);
  else if (d->owner)
    n = snprintf(text, sizeof text, "%s of %s", port_names[d->port],
                 d->owner->name);
  else
    n = snprintf(text, sizeof text, "%s", d->prefab);
  if (d->name && !d->owner && n < (int)sizeof text)
    n += snprintf(text + n, sizeof text - n, " \"%s\"", d->name);
  if (slot >= 0 && n < (int)sizeof text)
    snprintf(text + n, sizeof text - n, " slot %d", slot);
  return text;
}

static bool identity(sim_device *d, int slot, const char *type, double *out) {
  if (slot >= 0)
    return false;
  if (!strcmp(type, "PrefabHash"))
    *out = d->prefab_hash;
  else if (!strcmp(type, "NameHash"))
    *out = d->name_hash;
  else if (!strcmp(type, "ReferenceId"))
    *out = d->id;
  else
    return false;
  return true;
}

static struct property *add_property(sim_device *d, int slot,
                                     const char *type) {
  d->properties =
      checked(realloc(d->properties, (d->count + 1) * sizeof *d->properties));
  struct property *p = &d->properties[d->count++];
  p->slot = slot;
  p->type = checked(strdup(type));
  p->value = 0;
  p->set = false;
  return p;
}

/* Names for numbers of logic types. guide/devices.md has the same list. */
static const char *type_name(const char *type) {
  static const struct {
    int number;
    const char *name;
  } types[] = {
      {1, "Power"},
      {2, "Open"},
      {3, "Mode"},
      {4, "Error"},
      {5, "Pressure"},
      {6, "Temperature"},
      {7, "PressureExternal"},
      {8, "PressureInternal"},
      {9, "Activate"},
      {10, "Lock"},
      {11, "Charge"},
      {12, "Setting"},
      {13, "Reagents"},
      {14, "RatioOxygen"},
      {15, "RatioCarbonDioxide"},
      {16, "RatioNitrogen"},
      {17, "RatioPollutant"},
      {18, "RatioVolatiles"},
      {19, "RatioWater"},
      {20, "Horizontal"},
      {21, "Vertical"},
      {22, "SolarAngle"},
      {23, "Maximum"},
      {24, "Ratio"},
      {25, "PowerPotential"},
      {26, "PowerActual"},
      {27, "Quantity"},
      {28, "On"},
      {33, "RequiredPower"},
      {34, "HorizontalRatio"},
      {35, "VerticalRatio"},
      {36, "PowerRequired"},
      {37, "Idle"},
      {38, "Color"},
      {41, "RecipeHash"},
      {61, "CompletionRatio"},
      {62, "ClearMemory"},
      {63, "ExportCount"},
      {64, "ImportCount"},
      {65, "PowerGeneration"},
      {66, "TotalMoles"},
      {67, "Volume"},
      {68, "Plant"},
      {69, "Harvest"},
      {70, "Output"},
      {71, "PressureSetting"},
      {72, "TemperatureSetting"},
      {73, "TemperatureExternal"},
      {74, "Filtration"},
      {75, "AirRelease"},
      {76, "PositionX"},
      {77, "PositionY"},
      {78, "PositionZ"},
      {79, "VelocityMagnitude"},
      {84, "PrefabHash"},
      {165, "Channel0"},
      {166, "Channel1"},
      {167, "Channel2"},
      {168, "Channel3"},
      {169, "Channel4"},
      {170, "Channel5"},
      {171, "Channel6"},
      {172, "Channel7"},
      {173, "LineNumber"},
      {217, "ReferenceId"},
      {268, "NameHash"},
  };
  if (type[0] < '0' || type[0] > '9')
    return type;
  for (size_t i = 0; i < sizeof types / sizeof *types; ++i)
    if (atoi(type) == types[i].number)
      return types[i].name;
  return type; /* works like a name */
}

static bool device_get(sim_device *d, int slot, const char *type, double *out) {
  if (identity(d, slot, type, out))
    return true;
  struct property *p = find(d, slot, type);
  if (!p) {
    if (!d->lenient)
      return fail("cannot read %s of %s: nobody has set it", type,
                  describe(d, slot));
    p = add_property(d, slot, type);
  }
  *out = p->value;
  return true;
}

static bool device_set(sim_device *d, int slot, const char *type, double v) {
  double ignored;
  if (identity(d, slot, type, &ignored))
    return fail("%s of %s is read-only", type, describe(d, slot));
  struct property *p = find(d, slot, type);
  if (!p)
    p = add_property(d, slot, type);
  p->value = v;
  p->set = true;
  return true;
}

/* ---- What the chip can do ---- */

static bool to_slot(double x, int *slot) {
  if (!(x >= 0 && x < 1000 && x == floor(x)))
    return fail("there is no slot %g", x);
  *slot = (int)x;
  return true;
}

static bool on_port(const char *port, sim_device **out) {
  int i = port_index(port);
  if (i < 0)
    return fail("port %s is not supported here, use d0..d5 or db", port);
  *out = current->ports[i];
  return true;
}

static bool need_port(const char *port, sim_device **out) {
  return on_port(port, out) &&
         (*out || fail("nothing is connected to %s", port));
}

static bool need_id(double id, sim_device **out) {
  for (*out = devices; *out; *out = (*out)->next)
    if ((*out)->id == id)
      return true;
  return fail("there is no device with ReferenceId %.17g", id);
}

static bool chip_set(sim_device *d, int slot, const char *type, double v) {
  struct property *p = find(d, slot, type);
  bool same =
      p && p->set && (p->value == v || (p->value != p->value && v != v));
  if (!device_set(d, slot, type, v))
    return false;
  if (log_level == WRITES || (log_level == CHANGES && !same)) {
    if (line_open)
      printf(log_chip == current ? ", " : "; ");
    else
      printf("  tick %d (%.1f s): ", ticks + 1, (ticks + 1) * SIM_TICK_SECONDS);
    if (current->name && (!line_open || log_chip != current))
      printf("%s: ", current->name);
    log_chip = current;
    printf("%s %s = %.10g", describe(d, slot), type, v);
    line_open = true;
  }
  return true;
}

static bool batch_get(double prefab, const double *name, int slot,
                      const char *type, const char *mode, double *out) {
  static const char *const modes[] = {"Average", "Sum", "Minimum", "Maximum",
                                      "Count"};
  int m = 0;
  while (m < 5 && strcmp(mode, modes[m]) && !(mode[0] == '0' + m && !mode[1]))
    ++m;
  if (m == 5)
    return fail("unknown batch mode %s", mode);
  double sum = 0, low = 0, high = -INFINITY;
  int count = 0;
  for (sim_device *d = devices; d; d = d->next) {
    /* Count ignores the name: a bug of the game since the update of Q3 2026. */
    if (d->prefab_hash != prefab || (name && m != 4 && d->name_hash != *name))
      continue;
    double v = 0;
    if (m != 4 && !device_get(d, slot, type, &v))
      return false;
    sum += v;
    if (!count || v < low)
      low = v;
    if (v > high)
      high = v;
    ++count;
  }
  double results[] = {count ? sum / count : NAN, sum, low, high, count};
  *out = results[m];
  return true;
}

static bool batch_set(double prefab, const double *name, const char *type,
                      double v) {
  for (sim_device *d = devices; d; d = d->next)
    if (d->prefab_hash == prefab && (!name || d->name_hash == *name) &&
        !chip_set(d, -1, type, v))
      return false;
  return true;
}

/* The same sequence in every run, so that failures can be repeated. */
static uint32_t next_state(uint32_t x) {
  x ^= x << 13;
  x ^= x >> 17;
  return x ^ x << 5;
}

static double next_random(void) {
  random_state = next_state(random_state);
  return random_state / 4294967296.0;
}

/* ---- Turns ---- */

enum event { YIELD, SLEEP, LIMIT, RETURNED, FAULT };

struct turn {
  enum event event;
  double seconds; /* SLEEP */
  int lines;      /* chip.py only */
};

/* ---- The native chip ---- */

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static sim_chip *turn; /* the chip that may run, null for the scenario */
static struct turn native_turn;

static bool on_chip_thread(void) {
  return current && current->started &&
         pthread_equal(pthread_self(), current->thread);
}

static void only_on_chip(void) {
  if (!on_chip_thread())
    sim_fail(NULL, 0,
             "load, store, yield and the like are for the program, "
             "use sim_get and sim_set here");
}

/* Called on the chip thread: ends the turn and waits for the next one. */
static void end_turn(enum event event, double seconds) {
  sim_chip *self = current;
  pthread_mutex_lock(&lock);
  native_turn.event = event;
  native_turn.seconds = seconds;
  turn = NULL;
  pthread_cond_broadcast(&changed);
  while (turn != self)
    pthread_cond_wait(&changed, &lock);
  pthread_mutex_unlock(&lock);
}

static void *chip_thread(void *chip) {
  sim_chip *self = chip;
  pthread_mutex_lock(&lock); /* until self->thread is written */
  pthread_mutex_unlock(&lock);
  self->run(self->context);
  end_turn(RETURNED, 0); /* the scenario never gives another turn */
  return NULL;
}

static struct turn native_run(void) {
  current->operations = 0;
  clock_t start = clock();
  pthread_mutex_lock(&lock);
  turn = current;
  if (!current->started) {
    int e = pthread_create(&current->thread, NULL, chip_thread, current);
    if (e) {
      fprintf(stderr, "pthread_create: %s\n", strerror(e));
      exit(2);
    }
    current->started = true;
  }
  pthread_cond_broadcast(&changed);
  while (turn) {
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += 1;
    pthread_cond_timedwait(&changed, &lock, &until);
    /* Processor time, so that a pause in a debugger does not count. */
    if (turn &&
        (double)(clock() - start) / CLOCKS_PER_SEC > NATIVE_CPU_SECONDS) {
      native_turn.event = FAULT;
      fail("no yield, sleep or device access for %d s: an endless loop?",
           NATIVE_CPU_SECONDS);
      break;
    }
  }
  struct turn t = native_turn;
  pthread_mutex_unlock(&lock);
  return t;
}

/* A device access takes at least one line. This also gives other ticks to a
 * program that polls a device without yield. */
static void spend(void) {
  only_on_chip();
  if (current->operations == LINES_PER_TICK)
    end_turn(LIMIT, 0);
  ++current->operations;
}

static void need(const char *file, int line, bool ok) {
  if (ok)
    return;
  char reason[sizeof error];
  memcpy(reason, error, sizeof error);
  if (file)
    fail("%s:%d: %.450s", file, line, reason);
  end_turn(FAULT, 0);
}

double ic10_load(const char *file, int line, const char *port, double slot,
                 const char *type) {
  spend();
  sim_device *d;
  int s = -1;
  double v = 0;
  need(file, line,
       need_port(port, &d) && (slot == IC10_NO_SLOT || to_slot(slot, &s)) &&
           device_get(d, s, type, &v));
  return v;
}

void ic10_store(const char *file, int line, const char *port, double slot,
                const char *type, double value) {
  spend();
  sim_device *d;
  int s = -1;
  need(file, line,
       need_port(port, &d) && (slot == IC10_NO_SLOT || to_slot(slot, &s)) &&
           chip_set(d, s, type, value));
}

double ic10_load_id(const char *file, int line, double id, const char *type) {
  spend();
  sim_device *d;
  double v = 0;
  need(file, line, need_id(id, &d) && device_get(d, -1, type, &v));
  return v;
}

void ic10_store_id(const char *file, int line, double id, const char *type,
                   double value) {
  spend();
  sim_device *d;
  need(file, line, need_id(id, &d) && chip_set(d, -1, type, value));
}

double ic10_is_connected(const char *file, int line, const char *port) {
  spend();
  sim_device *d = NULL;
  need(file, line, on_port(port, &d));
  return d != NULL;
}

static double load_batch_by_hash(const char *file, int line, double prefab,
                                 const double *name, double slot,
                                 const char *type, const char *mode) {
  spend();
  double v = 0;
  int s = -1;
  need(file, line,
       (slot == IC10_NO_SLOT || to_slot(slot, &s)) &&
           batch_get(prefab, name, s, type, mode, &v));
  return v;
}

double ic10_load_batch(const char *file, int line, double prefab,
                       const char *name, double slot, const char *type,
                       const char *mode) {
  double h = name ? sim_hash(name) : 0;
  return load_batch_by_hash(file, line, prefab, name ? &h : NULL, slot, type,
                            mode);
}

static void store_batch_by_hash(const char *file, int line, double prefab,
                                const double *name, const char *type,
                                double value) {
  spend();
  need(file, line, batch_set(prefab, name, type, value));
}

void ic10_store_batch(const char *file, int line, double prefab,
                      const char *name, const char *type, double value) {
  double h = name ? sim_hash(name) : 0;
  store_batch_by_hash(file, line, prefab, name ? &h : NULL, type, value);
}

void ic10_yield(void) {
  only_on_chip();
  end_turn(YIELD, 0);
}
void ic10_sleep(double seconds) {
  only_on_chip();
  end_turn(SLEEP, seconds);
}
double ic10_hash(const char *text) { return sim_hash(text); }

/* The simulation may use it too. */
double ic10_random(void) {
  if (on_chip_thread())
    spend();
  return next_random();
}

void ic10_unsupported(const char *file, int line, const char *text) {
  need(file, line, fail("ic10_line(\"%s\") works only on the chip", text));
}

/* ---- ic10_functions.h ---- */

/* They have no source location to report. */
static const char *port_text(int port, char *out) {
  if (port == IC10_DB)
    return "db";
  sprintf(out, "d%d", port);
  return out;
}

double __ic10_load(int port, const char *type) {
  char text[16];
  return ic10_load(NULL, 0, port_text(port, text), IC10_NO_SLOT, type);
}
void __ic10_store(int port, const char *type, double value) {
  char text[16];
  ic10_store(NULL, 0, port_text(port, text), IC10_NO_SLOT, type, value);
}
double __ic10_load_slot(int port, int slot, const char *type) {
  char text[16];
  /* -1 has a meaning for ic10_load. */
  return ic10_load(NULL, 0, port_text(port, text), slot < 0 ? -2 : slot, type);
}
void __ic10_store_slot(int port, int slot, const char *type, double value) {
  char text[16];
  ic10_store(NULL, 0, port_text(port, text), slot < 0 ? -2 : slot, type, value);
}
double __ic10_is_connected(int port) {
  char text[16];
  return ic10_is_connected(NULL, 0, port_text(port, text));
}
double __ic10_load_type(int port, int type) {
  char text[16];
  sprintf(text, "%d", type);
  return __ic10_load(port, type_name(text));
}
void __ic10_store_type(int port, int type, double value) {
  char text[16];
  sprintf(text, "%d", type);
  __ic10_store(port, type_name(text), value);
}
double __ic10_load_id(double id, const char *type) {
  return ic10_load_id(NULL, 0, id, type);
}
void __ic10_store_id(double id, const char *type, double value) {
  ic10_store_id(NULL, 0, id, type, value);
}
double __ic10_load_batch(double prefab, const char *type, const char *mode) {
  return load_batch_by_hash(NULL, 0, prefab, NULL, IC10_NO_SLOT, type, mode);
}
void __ic10_store_batch(double prefab, const char *type, double value) {
  store_batch_by_hash(NULL, 0, prefab, NULL, type, value);
}
double __ic10_load_batch_named(double prefab, double name, const char *type,
                               const char *mode) {
  return load_batch_by_hash(NULL, 0, prefab, &name, IC10_NO_SLOT, type, mode);
}
void __ic10_store_batch_named(double prefab, double name, const char *type,
                              double value) {
  store_batch_by_hash(NULL, 0, prefab, &name, type, value);
}
double __ic10_load_batch_slot(double prefab, int slot, const char *type,
                              const char *mode) {
  return load_batch_by_hash(NULL, 0, prefab, NULL, slot < 0 ? -2 : slot, type,
                            mode);
}
double __ic10_hash(const char *text) { return sim_hash(text); }

static bool need_stack(sim_device *d, sim_chip **out) {
  *out = d->chip;
  return *out || fail("%s has no chip to read from: connect the housing of "
                      "another chip",
                      describe(d, -1));
}

void __ic10_publish(const void *value, int size, const char *type) {
  spend();
  if (!current->type || strcmp(current->type, type)) {
    need(NULL, 0,
         !current->type || fail("a chip can publish values of one type only"));
    current->value = checked(malloc(size + 1));
    current->type = checked(strdup(type));
    current->size = size;
  }
  memcpy(current->value, value, size);
}

static int fetch(sim_device *d, void *out, int size, const char *type) {
  sim_chip *from = NULL;
  if (!d)
    return 0;
  need(NULL, 0, need_stack(d, &from));
  if (!from->type || strcmp(from->type, type) || from->size != size)
    return 0;
  memcpy(out, from->value, size);
  return 1;
}

int __ic10_fetch(int port, void *out, int size, const char *type) {
  spend();
  char text[16];
  sim_device *d = NULL;
  need(NULL, 0, on_port(port_text(port, text), &d));
  return fetch(d, out, size, type);
}

int __ic10_fetch_id(double id, void *out, int size, const char *type) {
  spend();
  sim_device *d = NULL;
  if (!(id > 0))
    return 0;
  need(NULL, 0, need_id(id, &d));
  return fetch(d, out, size, type);
}

void __ic10_yield(void) { ic10_yield(); }
void __ic10_sleep(double seconds) { ic10_sleep(seconds); }
double __ic10_random(void) { return ic10_random(); }

/* ---- The chip in chip.py ---- */

#ifndef IC10_PYTHON
#define IC10_PYTHON "python3"
#endif
#ifndef IC10_CHIP
#ifdef IC10_PACKAGE
#define IC10_CHIP next_to_this_file("chip.py")
/* Xcode starts programs in a folder of its own. */
static const char *next_to_this_file(const char *name) {
  static char path[4096];
  int folder = (int)(strrchr(__FILE__, '/') - __FILE__);
  snprintf(path, sizeof path, "%.*s/%s", folder, __FILE__, name);
  return path;
}
#else
#define IC10_CHIP "sdk/chip.py"
#endif
#endif

static void start_chip(sim_chip *c) {
  int in[2], out[2];
  if (pipe(in) || pipe(out)) {
    perror("pipe");
    exit(2);
  }
  fflush(NULL);
  signal(SIGPIPE, SIG_IGN);
  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    exit(2);
  }
  if (!pid) {
    dup2(in[0], 0);
    dup2(out[1], 1);
    close(in[0]);
    close(in[1]);
    close(out[0]);
    close(out[1]);
    execlp(IC10_PYTHON, IC10_PYTHON, IC10_CHIP, c->file, (char *)NULL);
    perror(IC10_PYTHON);
    _exit(127);
  }
  close(in[0]);
  close(out[1]);
  c->to = checked(fdopen(in[1], "w"));
  c->from = checked(fdopen(out[0], "r"));
  /* The chips that start later must not keep this one alive. */
  fcntl(in[1], F_SETFD, FD_CLOEXEC);
  fcntl(out[0], F_SETFD, FD_CLOEXEC);
}

/* A cell in the stack of another chip, or of the same one. chip.py answers this
 * between its ticks and while it waits for an answer itself. */
static bool cell(sim_device *d, const char *address, const char *value,
                 double *v) {
  sim_chip *c;
  char line[600];
  if (!need_stack(d, &c))
    return false;
  if (!c->to)
    start_chip(c);
  fprintf(c->to, value ? "cell %s %s\n" : "cell %s\n", address, value);
  fflush(c->to);
  if (!fgets(line, sizeof line, c->from))
    return fail("chip.py has stopped");
  line[strcspn(line, "\n")] = 0;
  if (line[0] == '!')
    return fail("%.500s", line + 2);
  *v = strtod(line, NULL);
  return true;
}

/* Device operands are ports or ReferenceIds, absent operands are "-". */
static bool target(const char *text, sim_device **out) {
  return text[0] == 'd' ? need_port(text, out)
                        : need_id(strtod(text, NULL), out);
}

static bool slot_operand(const char *text, int *slot) {
  *slot = -1;
  return !strcmp(text, "-") || to_slot(strtod(text, NULL), slot);
}

static bool serve(char **w, int n, double *v) {
  sim_device *d = NULL;
  int slot;
  if (!strcmp(w[0], "get") && n == 4)
    return target(w[1], &d) && slot_operand(w[2], &slot) &&
           device_get(d, slot, type_name(w[3]), v);
  if (!strcmp(w[0], "set") && n == 5)
    return target(w[1], &d) && slot_operand(w[2], &slot) &&
           chip_set(d, slot, type_name(w[3]), strtod(w[4], NULL));
  if (!strcmp(w[0], "stack") && (n == 3 || n == 4))
    return target(w[1], &d) && cell(d, w[2], n == 4 ? w[3] : NULL, v);
  if (!strcmp(w[0], "connected") && n == 2) {
    bool ok = w[1][0] != 'd' || on_port(w[1], &d);
    if (w[1][0] != 'd')
      need_id(strtod(w[1], NULL), &d);
    *v = d != NULL;
    return ok;
  }
  if ((!strcmp(w[0], "batchget") && n == 6) ||
      (!strcmp(w[0], "batchset") && n == 5)) {
    double name = strtod(w[2], NULL);
    const double *by_name = strcmp(w[2], "-") ? &name : NULL;
    if (n == 5)
      return batch_set(strtod(w[1], NULL), by_name, w[3], strtod(w[4], NULL));
    return slot_operand(w[3], &slot) &&
           batch_get(strtod(w[1], NULL), by_name, slot, w[4], w[5], v);
  }
  if (!strcmp(w[0], "rand") && n == 1) {
    *v = next_random();
    return true;
  }
  return fail("chip.py sent an unknown request %s", w[0]);
}

static struct turn chip_run(void) {
  struct turn t = {FAULT, 0, 0};
  char line[600];
  FILE *to_chip, *from_chip;
  if (!current->to)
    start_chip(current);
  to_chip = current->to;
  from_chip = current->from;
  fputs("tick\n", to_chip);
  fflush(to_chip);
  while (fgets(line, sizeof line, from_chip)) {
    line[strcspn(line, "\n")] = 0;
    if (!strncmp(line, "fault ", 6)) {
      fail("%.500s", line + 6);
      return t;
    }
    char *words[8], *rest = line;
    int n = 0;
    for (char *w; n < 7 && (w = strtok_r(rest, " ", &rest));)
      words[n++] = w;
    words[n] = NULL;
    if (n >= 2 && (!strcmp(words[0], "yield") || !strcmp(words[0], "limit") ||
                   !strcmp(words[0], "sleep"))) {
      t.event = words[0][0] == 'y' ? YIELD : words[0][0] == 'l' ? LIMIT : SLEEP;
      t.lines = atoi(words[1]);
      t.seconds = n > 2 ? strtod(words[2], NULL) : 0;
      return t;
    }
    double v = 0;
    if (n && serve(words, n, &v))
      fprintf(to_chip, "%a\n", v);
    else
      fprintf(to_chip, "! %s\n", error);
    fflush(to_chip);
  }
  fail("chip.py has stopped");
  return t;
}

/* ---- The scenario side ---- */

static struct {
  const char *name;
  void (*run)(void);
} *scenarios;
static int scenario_count;
/* The block of a language without SIMULATION: it defines this function. */
__attribute__((weak)) void ic10_simulation(void) {}
static void (*block)(void) = ic10_simulation;
static bool in_block;
static bool failed;

void sim_register_block(void (*run)(void)) { block = run; }

void sim_register(const char *name, void (*run)(void)) {
  scenarios =
      checked(realloc(scenarios, (scenario_count + 1) * sizeof *scenarios));
  scenarios[scenario_count].name = name;
  scenarios[scenario_count++].run = run;
}

void sim_fail(const char *file, int line, const char *format, ...) {
  va_list args;
  failed = true;
  end_line();
  printf("  after tick %d (%.1f s): ", ticks, sim_time());
  if (file)
    printf("%s:%d: check failed: ", file, line);
  va_start(args, format);
  vprintf(format, args);
  va_end(args);
  printf("\n");
  exit(1);
}

void sim_stop(const char *file, int line, const char *message) {
  sim_fail(file, line, "%s", message);
}

void sim_print(const char *format, ...) {
  va_list args;
  end_line();
  va_start(args, format);
  vprintf(format, args);
  va_end(args);
}

void sim_check_near(const char *file, int line, const char *text, double a,
                    double b, double tolerance) {
  if (!(fabs(a - b) <= tolerance))
    sim_fail(file, line, "%s is %.10g, not %.10g +- %g", text, a, b, tolerance);
}

/* ---- Chips ---- */

static void make_ports(sim_chip *c, const char *housing) {
  for (int i = 0; i < PORTS; ++i) {
    bool is_housing = c->name && i == PORTS - 1;
    sim_device *d = is_housing ? sim_add(housing, c->name)
                               : sim_add(port_names[i], NULL);
    d->lenient = true;
    d->owner = c->name ? c : NULL;
    d->port = i;
    c->ports[i] = d;
  }
  c->ports[PORTS - 1]->chip = c;
  chips = checked(realloc(chips, (chip_count + 1) * sizeof *chips));
  chips[chip_count++] = c;
}

/* --chip NAME=FILE of a project. */
static const char *chip_files[64];
static int file_count;
static int given_length; /* --ticks */

static void finish(const char *name);

static void finish_project(void) {
  if (!failed) {
    end_line();
    finish("simulation");
  }
}

sim_chip *sim_start_chip(const char *name, const char *program,
                         const char *housing, void (*run)(void *),
                         void *context) {
  sim_chip *c = checked(calloc(1, sizeof *c));
  if (ticks)
    sim_fail(NULL, 0, "add all chips before the first tick");
  if (chip_count == 64)
    sim_fail(NULL, 0, "too many chips");
  if (chip_count && !chips[0]->name)
    sim_fail(NULL, 0, "chips are added in the main of a project: see README.md");
  if (!chip_count) {
    if (log_level == QUIET)
      log_level = CHANGES;
    atexit(finish_project);
  }
  c->program = checked(strdup(program));
  c->name = checked(strdup(name ? name : program));
  c->run = run;
  c->context = context;
  size_t n = strlen(program);
  for (int i = 0; i < file_count; ++i)
    if (!strncmp(chip_files[i], program, n) && chip_files[i][n] == '=')
      c->file = chip_files[i] + n + 1;
  if (file_count && !c->file)
    sim_fail(NULL, 0, "no compiled program for %s: give all of them or none",
             program);
  make_ports(c, housing ? housing : "StructureCircuitHousing");
  return c;
}

static void run_function(void *function) {
  void (*run)(void);
  memcpy(&run, function, sizeof run);
  run();
}

sim_chip *sim_start_function(const char *name, const char *program,
                             void (*run)(void)) {
  void *copy = checked(malloc(sizeof run));
  memcpy(copy, &run, sizeof run);
  return sim_start_chip(name, program, NULL, run_function, copy);
}

int sim_length(int length) { return given_length ? given_length : length; }

sim_device *sim_add(const char *prefab, const char *name) {
  sim_device *d = checked(calloc(1, sizeof *d)), **end = &devices;
  d->prefab = checked(strdup(prefab));
  d->name = name ? checked(strdup(name)) : NULL;
  d->prefab_hash = sim_hash(prefab);
  d->name_hash = name ? sim_hash(name) : 0;
  d->id = next_id++;
  while (*end)
    end = &(*end)->next;
  return *end = d;
}

/* The port that a handle stands for, or null if it is a device. */
static sim_device **handle_port(sim_device *d, const char **name) {
  for (int c = -1; c < chip_count; ++c) {
    sim_chip *chip = c < 0 ? &only : chips[c];
    for (int i = 0; i < PORTS; ++i)
      if (d == &chip->handles[i]) {
        if (chip == &only && chip_count && chips[0]->name)
          sim_fail(NULL, 0, "%s of which chip? Use sim_port, in Swift the "
                            "result of Sim.chip", port_names[i]);
        *name = port_names[i];
        return &chip->ports[i];
      }
  }
  return NULL;
}

sim_device *sim_port(sim_chip *chip, sim_device *port) {
  for (int i = 0; i < PORTS; ++i)
    if (port == &only.handles[i])
      return &chip->handles[i];
  sim_fail(NULL, 0, "sim_port needs a port: d0..d5 or db");
}

/* The device behind a port or the device itself. */
static sim_device *resolve(sim_device *d) {
  const char *name;
  sim_device **port = handle_port(d, &name);
  if (port && !*port)
    sim_fail(NULL, 0, "nothing is connected to %s", name);
  if (!d)
    sim_fail(NULL, 0, "sim_get or sim_set of a null device");
  return port ? *port : d;
}

void sim_connect(sim_device *port, sim_device *d) {
  const char *name;
  sim_device **place = handle_port(port, &name);
  if (!place)
    sim_fail(NULL, 0, "sim_connect needs a port: d0..d5 or db");
  *place = d ? resolve(d) : NULL;
}

/* Slot -1 is the device itself, as in the macros. */
static void sim_slot(int slot) {
  int ignored;
  if (slot != -1 && !to_slot(slot, &ignored))
    sim_fail(NULL, 0, "%s", error);
}

void sim_set_value(sim_device *d, int slot, const char *type, double v) {
  sim_slot(slot);
  if (!device_set(resolve(d), slot, type, v))
    sim_fail(NULL, 0, "%s", error);
}

double sim_get_value(sim_device *d, int slot, const char *type) {
  double v = 0;
  sim_slot(slot);
  if (!device_get(resolve(d), slot, type, &v))
    sim_fail(NULL, 0, "%s", error);
  return v;
}

int sim_ticks(void) { return ticks; }
double sim_time(void) { return ticks * SIM_TICK_SECONDS; }

static void run_chip(sim_chip *c) {
  current = c;
  if (c->sleeping) {
    --c->sleeping;
  } else if (!c->returned) {
    struct turn t = c->file ? chip_run() : native_run();
    if (t.lines > c->most_lines)
      c->most_lines = t.lines;
    if (t.event == FAULT) {
      sim_fail(NULL, 0, "%s%sthe chip has stopped: %s", c->name ? c->name : "",
               c->name ? ": " : "", error);
    } else if (t.event == RETURNED) {
      c->returned = true;
    } else if (t.event == SLEEP) {
      /* The chip continues in the first tick after the time is over. */
      double skip = ceil(t.seconds / SIM_TICK_SECONDS) - 1;
      c->sleeping = skip > 0 ? skip < 1e9 ? (int)skip : 1000000000 : 0;
    } else if (t.event == LIMIT && !c->limit_reported) {
      c->limit_reported = true;
      end_line();
      printf("  tick %d: note: %s%s%d %s without yield, the rest of the tick is "
             "lost\n",
             ticks + 1, c->name ? c->name : "", c->name ? ": " : "",
             LINES_PER_TICK, c->file ? "lines" : "device operations");
    }
  }
  current = NULL;
}

void sim_tick(void) {
  if (in_block)
    sim_fail(NULL, 0,
             "sim_tick and sim_run are for SCENARIO: SIMULATION runs "
             "every tick by itself");
  /* The game promises no order. This one is the same in every run. */
  static uint32_t state = 88172645u;
  static sim_chip *order[64];
  for (int i = 0; i < chip_count; ++i) {
    state = next_state(state);
    int j = (int)(state % (uint32_t)(i + 1));
    order[i] = order[j];
    order[j] = chips[i];
  }
  for (int i = 0; i < chip_count; ++i)
    run_chip(order[i]);
  end_line();
  ++ticks;
}

void sim_run(int n) {
  while (n-- > 0)
    sim_tick();
}

/* ---- The program ---- */

static void run_main(void *unused) {
  (void)unused;
  ic10_main();
}

static void make_only_chip(void) {
  only.run = run_main;
  make_ports(&only, NULL);
}

/* A misspelled name looks like a value that nobody has set. */
static void report_unset(void) {
  for (sim_device *d = devices; d; d = d->next)
    for (int i = 0; i < d->count; ++i)
      if (!d->properties[i].set)
        printf("  note: %s %s was read as 0, nobody has set it\n",
               describe(d, d->properties[i].slot), d->properties[i].type);
}

static void finish(const char *name) {
  report_unset();
  printf("ok   %s: %d ticks, %.1f s", name, ticks, sim_time());
  if (only.file)
    printf(", at most %d lines per tick", only.most_lines);
  else if (file_count)
    for (int i = 0; i < chip_count; ++i)
      printf("%s%s %d", i ? ", " : ", most lines per tick: ", chips[i]->name,
             chips[i]->most_lines);
  printf("\n");
  fflush(stdout);
}

static void run_here(int i) {
  make_only_chip();
  scenarios[i].run();
  finish(scenarios[i].name);
}

/* Without scenarios: the program and its SIMULATION block, if any. */
static void run_program(int count) {
  make_only_chip();
  while (count-- > 0) {
    in_block = true;
    block();
    in_block = false;
    sim_tick();
  }
  finish("simulation");
}

/* The program keeps its state in globals, so each scenario gets a process. */
static bool run_apart(int i) {
  fflush(NULL);
  pid_t pid = fork();
  if (pid < 0) {
    perror("fork");
    exit(2);
  }
  if (!pid) {
    run_here(i);
    exit(0);
  }
  int status;
  while (waitpid(pid, &status, 0) < 0)
    if (errno != EINTR) {
      perror("waitpid");
      exit(2);
    }
  if (WIFEXITED(status) && !WEXITSTATUS(status))
    return true;
  if (WIFSIGNALED(status))
    printf("  crashed: %s\n", strsignal(WTERMSIG(status)));
  printf("FAIL %s\n", scenarios[i].name);
  return false;
}

#ifdef IC10_PACKAGE
/* In a build by Package.swift a program in Swift keeps the symbol main, and the
 * linker makes ic10_start the entry of the process. A program in C has
 * ic10_main, as with sim.py, and starts in the main below. */
int ic10_start(int argc, char **argv);
__attribute__((weak)) int main(int argc, char **argv) {
  return ic10_start(argc, argv);
}
__attribute__((weak)) int ic10_main(void) { return main(0, NULL); }
#define main ic10_start
#endif

/* The options of a project, whose main is not the one below. The loaders of
 * Linux and macOS give constructors the arguments of the process. */
__attribute__((constructor)) static void read_options(int argc, char **argv) {
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--trace"))
      log_level = WRITES;
    else if (!strcmp(argv[i], "--ticks") && i + 1 < argc)
      given_length = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--chip") && i + 1 < argc &&
             strchr(argv[++i], '=') && file_count < 64)
      chip_files[file_count++] = argv[i];
  }
}

int main(int argc, char **argv) {
  int chosen[256], count = 0, length = 200;
  bool list = false;
#ifdef IC10_PACKAGE
  setvbuf(stdout, NULL, _IOLBF, 0); /* the console of Xcode may be a pipe */
#endif
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--trace")) {
      log_level = WRITES;
    } else if (!strcmp(argv[i], "--ticks") && i + 1 < argc) {
      length = atoi(argv[++i]);
    } else if (!strcmp(argv[i], "--list")) {
      list = true;
    } else if (!strcmp(argv[i], "--chip") && i + 1 < argc) {
      only.file = argv[++i];
    } else {
      int j = 0;
      while (j < scenario_count && strcmp(scenarios[j].name, argv[i]))
        ++j;
      if (j == scenario_count || count == 256) {
        fprintf(stderr,
                "no scenario %s\nusage: %s [--trace] [--ticks N] [--list] "
                "[--chip program.ic10] [scenario ...]\n",
                argv[i], argv[0]);
        return 2;
      }
      chosen[count++] = j;
    }
  }
  if (!count)
    for (; count < scenario_count && count < 256; ++count)
      chosen[count] = count;
  if (list) {
    for (int i = 0; i < count; ++i)
      printf("%s\n", scenarios[chosen[i]].name);
    return 0;
  }
  if (!count) {
    if (log_level == QUIET)
      log_level = CHANGES;
    run_program(length);
    return 0;
  }
  if (count == 1) { /* no fork: easier for debuggers */
    run_here(chosen[0]);
    return 0;
  }
  int failed = 0;
  for (int i = 0; i < count; ++i)
    failed += !run_apart(chosen[i]);
  printf("%d of %d scenarios passed\n", count - failed, count);
  return failed != 0;
}
