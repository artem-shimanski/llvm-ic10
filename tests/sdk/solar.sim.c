#include "ic10_sim.h"
#include <math.h>

/* A sun that crosses the sky and panels whose power depends on how well they
 * face it. The angles follow solar.c: the sensor measures from the zenith, a
 * panel stands 90 degrees further. */

#define PANELS 4
static const double FULL = 500, RADIAN = 3.14159265358979323846 / 180;

static sim_device *panels[PANELS];

static double cosine(double degrees) { return cos(degrees * RADIAN); }

static void sun(double vertical, double horizontal) {
  sim_set(d0, Vertical, vertical);
  sim_set(d0, Horizontal, horizontal);
}

/* What the panels give in their present position. */
static double update_power(void) {
  double total = 0;
  for (int i = 0; i < PANELS; ++i) {
    double v = sim_get(panels[i], Vertical) - 90 - sim_get(d0, Vertical);
    double h = sim_get(panels[i], Horizontal) - sim_get(d0, Horizontal);
    double charge = fmax(0, FULL * cosine(v) * cosine(h));
    sim_set(panels[i], Charge, charge);
    total += charge;
  }
  return total;
}

/* Two panels of each kind; one of each is on a port. */
static void build(void) {
  for (int i = 0; i < PANELS; ++i) {
    panels[i] = sim_add(i < 2 ? "StructureSolarPanel" : "StructureSolarPanelDual",
                        0);
    sim_set(panels[i], Vertical, 0);
    sim_set(panels[i], Horizontal, 0);
  }
  sim_connect(d2, panels[0]);
  sun(-75, 90);
  update_power();
}

SCENARIO(follows_the_sun) {
  build();
  sim_connect(d3, panels[2]);
  sim_tick();
  for (double v = -75; v <= 75; v += 0.5) {
    sun(v, 90 + v / 5);
    double before = update_power();
    sim_tick();
    for (int i = 0; i < PANELS; ++i) {
      SIM_CHECK_NEAR(sim_get(panels[i], Vertical), v + 90, 1e-9);
      SIM_CHECK_NEAR(sim_get(panels[i], Horizontal), 90 + v / 5, 1e-9);
    }
    /* The panels move after the program has read their power. */
    SIM_CHECK_NEAR(sim_get(d1, Setting), before, 1e-6);
    SIM_CHECK_NEAR(update_power(), PANELS * FULL, 1e-6);
  }
}

SCENARIO(works_without_optional_devices) {
  build();
  sim_connect(d1, 0);
  sim_connect(d3, 0);
  sim_run(2);
  SIM_CHECK(sim_get(panels[1], Vertical) == 15);
  SIM_CHECK(sim_get(panels[2], Vertical) == 0); /* its kind is not on d3 */
}

SCENARIO(survives_unplugging_a_panel) {
  build();
  sim_connect(d3, panels[2]);
  sim_run(2);
  sim_connect(d2, 0);
  sun(10, 100);
  sim_tick();
  SIM_CHECK(sim_get(panels[0], Vertical) == 15);
  SIM_CHECK(sim_get(panels[3], Vertical) == 100);
}
