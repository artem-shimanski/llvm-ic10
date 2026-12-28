#include "ic10_sim.h"

SCENARIO(mean_of_sixteen) {
  sim_set(d0, Pressure, 100);
  sim_run(1 + 8);
  SIM_CHECK(sim_get(d1, Setting) == 50);
  SIM_CHECK(sim_get(d2, On) == 1);
  sim_run(20);
  SIM_CHECK(sim_get(d1, Setting) == 100);
  SIM_CHECK(sim_get(d2, On) == 0);
}
