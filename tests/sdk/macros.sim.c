#include "ic10_sim.h"
#include <math.h>

SCENARIO(every_macro) {
  sim_device *a = sim_add("StructureGasSensor", "A");
  sim_device *b = sim_add("StructureWallHeater", "B");
  sim_device *one = sim_add("StructureBattery", "Main one");
  sim_device *two = sim_add("StructureBattery", "Spare");
  sim_connect(d0, a);
  sim_connect(d1, b);
  sim_connect(d2, two);
  sim_set(a, Temperature, 300.5);
  sim_set_slot(a, 1, Quantity, 7);
  sim_set(one, Mode, 0);
  sim_set(two, Lock, 0);
  sim_connect(d5, 0);
  sim_set(one, Charge, 10);
  sim_set(two, Charge, 30);
  sim_set_slot(one, 0, Charge, 1);
  sim_set_slot(two, 0, Charge, 2);

  sim_tick();
  SIM_CHECK(sim_get(db, Setting) == 0);
  sim_tick();
  SIM_CHECK(sim_get(db, Setting) == 301.5);
  SIM_CHECK(sim_get_slot(a, 2, Quantity) == 7);
  SIM_CHECK(sim_get(a, HasPort) == 1);
  SIM_CHECK(sim_get(b, On) == 1);
  SIM_CHECK(sim_get(b, Copy) == 300.5);
  sim_run(2); /* 1.2 s are three ticks */
  SIM_CHECK(sim_get(one, Mode) == 0);
  sim_tick();
  SIM_CHECK(sim_get(one, Mode) == 3 && sim_get(two, Mode) == 3);
  SIM_CHECK(sim_get(one, Lock) == 1 && sim_get(two, Lock) == 0);
  SIM_CHECK(sim_get(db, Average) == 20 && sim_get(db, Sum) == 40);
  SIM_CHECK(sim_get(db, Minimum) == 10 && sim_get(db, Maximum) == 30);
  SIM_CHECK(sim_get(db, Count) == 2 && sim_get(db, Named) == 10);
  SIM_CHECK(sim_get(db, Slots) == 3);
  SIM_CHECK(isnan(sim_get(db, NoAverage)));
  SIM_CHECK(sim_get(db, NoMaximum) == -INFINITY);
  SIM_CHECK(sim_get(one, On) == 1 && sim_get(db, Hashed) == 40);
  SIM_CHECK(sim_get(db, Hash) == sim_hash("Main one"));
  SIM_CHECK(sim_get(db, Random) >= 0 && sim_get(db, Random) < 1);
  sim_run(10); /* nothing happens after main */
}
