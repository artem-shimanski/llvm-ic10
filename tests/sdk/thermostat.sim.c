#include "ic10_sim.h"

/* A room that leaks heat. d0: sensor, d1: heater, d2: cooler. */

static double room(void) { return sim_get(d0, Temperature) - 273.15; }

/* The program sees `celsius` and answers in the same tick. */
static void show(double celsius) {
  sim_set(d0, Temperature, celsius + 273.15);
  sim_tick();
}

static void live(int ticks, double outside) {
  while (ticks-- > 0) {
    double heat = sim_get(d1, On), cold = sim_get(d2, On);
    SIM_CHECK(!(heat && cold));
    show(room() + 0.002 * (outside - room()) + 0.2 * heat - 0.2 * cold);
  }
}

SCENARIO(warms_a_cold_room) {
  show(5);
  live(400, -20);
  for (int i = 0; i < 400; ++i) {
    live(1, -20);
    SIM_CHECK(room() > 17.5 && room() < 20.5);
  }
}

SCENARIO(cools_a_hot_room) {
  show(40);
  live(400, 50);
  for (int i = 0; i < 400; ++i) {
    live(1, 50);
    SIM_CHECK(room() > 21.5 && room() < 25.5);
  }
}

SCENARIO(does_not_flicker_between_thresholds) {
  sim_tick(); /* up to the first yield */
  show(19);
  SIM_CHECK(sim_get(d1, On) == 0);
  show(17.9);
  SIM_CHECK(sim_get(d1, On) == 1);
  show(19);
  SIM_CHECK(sim_get(d1, On) == 1);
  show(20.1);
  SIM_CHECK(sim_get(d1, On) == 0);
  show(24);
  SIM_CHECK(sim_get(d2, On) == 0);
  show(25.1);
  SIM_CHECK(sim_get(d2, On) == 1);
  show(24);
  SIM_CHECK(sim_get(d2, On) == 1);
  show(21.9);
  SIM_CHECK(sim_get(d2, On) == 0);
}
