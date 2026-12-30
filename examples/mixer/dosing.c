#include "ic10.h"
#include "recipes.h"

/* Fills a tank with hot and cold gas until it has the pressure and temperature
 * that the chip with the recipes asks for.
 *
 * d0: gas sensor or pipe analyzer of the tank
 * d1: valve that empties the tank
 * d5: housing of the chip with the recipes
 * Anywhere on the network: the volume pumps "Hot Pump" and "Cold Pump". */

CHIP(dosing) {
  int too_hot = 0;
  for (;;) {
    yield();
    Target target;
    /* By the label it would be receive_named("Recipes", &target). */
    if (!receive(d5, &target)) {
      store_named("StructureVolumePump", "Hot Pump", On, 0);
      store_named("StructureVolumePump", "Cold Pump", On, 0);
      continue;
    }
    store(d1, Open, target.venting);
    int filling = load(d0, Pressure) < target.pressure;
    /* Two limits, so that the pumps do not take turns every tick. */
    double temperature = load(d0, Temperature);
    if (temperature > target.temperature + 10)
      too_hot = 1;
    else if (temperature < target.temperature - 10)
      too_hot = 0;
    store_named("StructureVolumePump", "Hot Pump", On, filling && !too_hot);
    store_named("StructureVolumePump", "Cold Pump", On, filling && too_hot);
  }
}
