#include "test.h"
/* The builtins, and the same with a trap: see IC10OverflowChecks.cpp. */
#define CHECK(op, a, b, type)                                                  \
  do {                                                                         \
    type r;                                                                    \
    OUT(__builtin_##op##_overflow(a, b, &r));                                  \
    OUT(r);                                                                    \
  } while (0)
void test(void) {
  int a = INT(0), b = INT(1);
  unsigned ua = UINT(0), ub = UINT(1);
  CHECK(add, a, b, int);
  CHECK(sub, a, b, int);
  CHECK(mul, a, b, int);
  CHECK(add, a, 1, int);
  CHECK(sub, a, 5, int);
  CHECK(sub, b, -3, int);
  CHECK(mul, b, 3, int);
  CHECK(add, ua, ub, unsigned);
  CHECK(sub, ua, ub, unsigned);
  CHECK(mul, ua, ub, unsigned);
  int r;
  if (__builtin_mul_overflow(a, a, &r) || __builtin_add_overflow(r, b, &r))
    r = -1;
  OUT(r);
}
