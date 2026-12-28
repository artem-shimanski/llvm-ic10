#include "ic10_sim.h"

SCENARIO(runs) {
  sim_connect(d0, 0);
  sim_connect(d1, sim_add("StructureGasSensor", "Strict"));
  sim_set(db, On, 0);
  sim_run(3);
  sim_set(db, On, 1);
  sim_run(2);
  SIM_CHECK(sim_get(db, Setting) == 1);
}
