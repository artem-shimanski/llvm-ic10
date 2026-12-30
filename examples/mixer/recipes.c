#include "ic10.h"
#include "recipes.h"

/* Chooses what is to be mixed. The other chip reads it.
 *
 * d0: dial with the number of the recipe, 0 to 3 */
CHIP(recipes) {
  for (;;) {
    yield();
    double dial = load(d0, Setting);
    Target target = {0, 0, 1};
    if (dial == 1)
      target = (Target){2000, 1200, 0};
    if (dial == 2)
      target = (Target){5000, 460, 0};
    if (dial == 3)
      target = (Target){1500, 1000, 0};
    publish(target);
  }
}
