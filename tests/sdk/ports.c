/* Optional devices, which come and go. */
#include "ic10.h"
#include "ic10_functions.h"

SIMULATION {
  static sim_device *devices[2];
  if (sim_ticks() == 0) {
    devices[0] = sim_add("StructureGasSensor", 0);
    devices[1] = sim_add("StructureWallLight", 0);
    sim_connect(d3, 0);
  }
  sim_set(devices[0], Setting, sim_ticks());
  sim_connect(d0, sim_ticks() & 1 ? devices[0] : 0);
  sim_connect(d1, sim_ticks() & 2 ? devices[1] : 0);
  sim_connect(d2, sim_ticks() & 4 ? devices[0] : 0);
}

int main(void) {
  int ticks = 0;
  for (;;) {
    yield();
    store(db, Setting, ++ticks);
    if (is_connected(d0))
      store(d4, Setting, load(d0, Setting));
    else
      store(d4, Mode, ticks);
    if (!is_connected(d1) && !is_connected(d3))
      store(d5, Mode, ticks);
    int count = 0;
    for (int i = 0; i < 4; ++i)
      if (__ic10_is_connected(i))
        ++count;
    store(d4, Count, count);
    /* The answer is older than the pause, so the test cannot move behind it. */
    double before = is_connected(d2);
    yield();
    if (before)
      store(d5, Before, ticks);
    /* The answer is needed twice. */
    double now = is_connected(d1);
    if (now)
      store(d5, Now, now);
    if (!is_connected(db))
      continue;
    while (!is_connected(d0))
      yield();
    store(d5, On, 1);
  }
}
