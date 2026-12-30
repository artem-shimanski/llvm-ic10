#ifndef RECIPES_H
#define RECIPES_H

/* What the chip with the recipes publishes. */
typedef struct {
  double pressure, temperature;
  int venting; /* let the gas out instead */
} Target;

#endif
