/* Mistakes in SIMULATION; -DCASE picks one. */
#include "ic10.h"

static int calls = 0;

SIMULATION {
  static double level = 5;
  sim_device *tank = 0;
  if (sim_ticks() == 0)
    tank = sim_add("StructureTank", "Tank");
  (void)tank;
  sim_print("call %d\n", ++calls);
  level += sim_get(d1, On) + sim_get_slot(d1, 0, Quantity) + sim_time();
  sim_set(d0, Setting, level);
  sim_set_slot(d0, 1, Quantity, level);
  sim_connect(d2, 0);
  SIM_CHECK_NEAR(level, level, 1);
#if CASE == 1
  sim_set(d0, Setting, load(d1, On));
#elif CASE == 2
  SIM_CHECK(calls < 3);
#elif CASE == 3 && !defined(__ic10__)
  sim_tick();
#elif CASE == 4
  sim_set(d2, On, 1);
#endif
}

#ifndef NO_MAIN
int main(void) {
  for (;;) {
    yield();
    store(d1, Setting, load(d0, Setting));
  }
}
#endif
