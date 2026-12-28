#include "test.h"
#define abs_ __builtin_fabs
void test(void) {
  double x = IN(2), y = IN(3);
  OUT(x + y); OUT(x - y); OUT(x * y); OUT(x / y); OUT(-x);
  OUT(abs_(x));
  OUT(__builtin_floor(x)); OUT(__builtin_ceil(x)); OUT(__builtin_trunc(x));
  OUT(__builtin_rint(x)); OUT(__builtin_round(x));
  OUT(__builtin_fmin(x, y)); OUT(__builtin_fmax(x, y));
  OUT(__builtin_fmod(x, y));
  OUT(__builtin_copysign(x, y) + 0.0);
  OUT(__builtin_sqrt(abs_(x)));
  if (abs_(x) < 1e9) { OUT((int)x); OUT((unsigned)abs_(x)); }
  OUT(INT(0)); OUT(UINT(0));
  OUT(0.1); OUT(1e-7); OUT(1.5e20); OUT(6.02214076e23);
}
