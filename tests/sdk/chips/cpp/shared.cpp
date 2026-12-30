#include "chips.h"

// Uses the call stack, which must not touch the published value.
__attribute__((noinline)) double scaled(double x) {
  double list[4];
  for (int i = 0; i < 4; ++i)
    list[i] = x * (i + 1);
  return list[int(x) % 4] / (int(x) % 4 + 1) * 10;
}
