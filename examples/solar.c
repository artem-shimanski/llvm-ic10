#include "ic10.h"

/* Dual-axis solar tracking for any number of panels, after "Solar Logic
 * Circuits Guide" on the Stationeers wiki.
 *
 *   d0  daylight sensor, facing up
 *   d1  display for the total power in watts (optional)
 *   d2  any panel of the first kind
 *   d3  any panel of the second kind, such as the dual or heavy one (optional)
 *
 * The panels on d2 and d3 only tell their kind. Every panel of these kinds on
 * the network follows the sun.
 *
 * Placement: the data port of the sensor to the north, the power ports of the
 * panels to the east. If the power ports face west, turn the sensor so that its
 * data port faces south, or set HORIZONTAL_OFFSET to 180. */

#ifndef HORIZONTAL_OFFSET
#define HORIZONTAL_OFFSET 0
#endif

/* Turns all panels of one kind and gives their total power. */
static double track(double kind, double horizontal, double vertical) {
  store_batch_hash(kind, Horizontal, horizontal);
  store_batch_hash(kind, Vertical, vertical);
  return load_batch_hash(kind, Charge, Sum);
}

/* A morning for a run without the game: sdk/sim.py examples/solar.c */
SIMULATION {
  double sun = -75 + sim_time() / 2;
  sim_set(d0, Vertical, sun);
  sim_set(d0, Horizontal, 90);
  /* The better the panel faces the sun, the more it gives. */
  double miss = sim_get(d2, Vertical) - 90 - sun;
  sim_set(d2, Charge, miss * miss < 8100 ? 500 * (1 - miss * miss / 8100) : 0);
  sim_connect(d3, 0); /* there is no second kind */
}

int main(void) {
  for (;;) {
    yield();
    /* The sensor measures from the zenith, a panel from the horizon. */
    double vertical = load(d0, Vertical) + 90;
    double horizontal = load(d0, Horizontal) + HORIZONTAL_OFFSET;

    double power = 0;
    if (is_connected(d2))
      power = track(load(d2, PrefabHash), horizontal, vertical);
    if (is_connected(d3))
      power += track(load(d3, PrefabHash), horizontal, vertical);
    if (is_connected(d1))
      store(d1, Setting, power);
  }
}
