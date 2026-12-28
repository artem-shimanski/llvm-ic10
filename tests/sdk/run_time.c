/* Ports and logic types that are known only at run time. */
#include "ic10.h"
#include "ic10_functions.h"

SIMULATION {
  sim_set(d0, Temperature, 100 + sim_ticks());
  sim_set(d1, Pressure, 200 + sim_ticks());
  sim_set(d2, Setting, sim_ticks() % 2 ? 6 : 5);
}

int main(void) {
  for (;;) {
    yield();
    int type = load(d2, Setting);
    /* The two branches differ only in a name and must not be merged. */
    if (type == 6)
      __ic10_store(3, "Setting", __ic10_load(0, "Temperature"));
    else
      __ic10_store(3, "Mode", __ic10_load(1, "Pressure"));
    __ic10_store_type(4, 12, __ic10_load_type(type == 6 ? 0 : 1, type));
    for (int i = 3; i < 6; ++i)
      __ic10_store(i, "On", i == type);
  }
}
