#include "ic10.h"

/* d0: gas sensor, d1: heater, d2: cooler. Keeps 18..25 C with hysteresis. */

static double celsius(double kelvin) { return kelvin - 273.15; }

/* A cold day for a run without the game: sdk/sim.py examples/thermostat.c */
SIMULATION {
  static double room = 290;
  room += 0.1 * sim_get(d1, On) - 0.1 * sim_get(d2, On) - 0.02;
  sim_set(d0, Temperature, room);
}

int main(void) {
  int heating = 0, cooling = 0;
  for (;;) {
    yield();
    double t = celsius(load(d0, Temperature));
    if (t < 18)
      heating = 1;
    else if (t > 20)
      heating = 0;
    if (t > 25)
      cooling = 1;
    else if (t < 22)
      cooling = 0;
    store(d1, On, heating);
    store(d2, On, cooling);
  }
}
