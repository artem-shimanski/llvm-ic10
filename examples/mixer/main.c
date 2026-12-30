/* The world around the chips, for runs without the game:
 *
 *     python3 sdk/sim.py examples/mixer
 *
 * This file does not get into the programs for the game. */
#include "ic10.h"

CHIP(recipes);
CHIP(dosing);

int main(void) {
  sim_chip *a = sim_add_chip("Recipes", recipes);
  sim_chip *b = sim_add_chip("Dosing", dosing);
  sim_connect(sim_port(b, d5), sim_port(a, db));
  sim_device *hot = sim_add("StructureVolumePump", "Hot Pump");
  sim_device *cold = sim_add("StructureVolumePump", "Cold Pump");
  sim_set(hot, On, 0);
  sim_set(cold, On, 0);

  /* The tank: an amount of gas, and the same times its temperature. */
  double amount = 1, heat = 300;
  SIM_RUN(600) {
    double from_hot = 0.1 * sim_get(hot, On), from_cold = 0.1 * sim_get(cold, On);
    amount += from_hot + from_cold;
    heat += from_hot * 2400 + from_cold * 300;
    if (sim_get(sim_port(b, d1), Open) && amount > 0.01) {
      amount *= 0.8;
      heat *= 0.8;
    }
    sim_set(sim_port(b, d0), Pressure, heat);
    sim_set(sim_port(b, d0), Temperature, heat / amount);

    /* Every recipe gets 150 ticks and has to be ready at the end of them. */
    int recipe = sim_ticks() / 150 + 1;
    sim_set(sim_port(a, d0), Setting, recipe % 4);
    if (sim_ticks() % 150 == 149 && recipe < 3) {
      SIM_CHECK_NEAR(heat / amount, recipe == 1 ? 1200 : 460, 40);
      SIM_CHECK(heat >= (recipe == 1 ? 2000 : 5000));
    }
  }
}
