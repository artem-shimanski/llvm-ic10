/* Forms of minimum and maximum. All of them must give what C says for NaN. */
/* instructions: min max clamp */
#include "test.h"
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
static double limit(double x, double low, double high) {
  if (x < low) return low;
  if (x > high) return high;
  return x;
}
void test(void) {
  double x = IN(2), y = IN(3);
  int i = INT(0), j = INT(1);
  OUT(MIN(x, y)); OUT(MAX(x, y)); OUT(MIN(y, x)); OUT(MAX(y, x));
  OUT(x <= y ? x : y); OUT(x >= y ? y : x); OUT(!(x < y) ? x : y); OUT(!(x < y) ? y : x);
  OUT(MIN(x, 100)); OUT(MIN(100, x)); OUT(MAX(x, 3)); OUT(MAX(3, x)); OUT(MAX(0, x));
  OUT(!(x > 5) ? 5 : x); OUT(!(x > 5) ? x : 5);
  OUT(MAX(1, MIN(100, x))); OUT(MIN(100, MAX(1, x))); OUT(MAX(MIN(x, 100), 1));
  OUT(limit(x, 1, 100)); OUT(limit(y, 0, 1)); OUT(limit(x, -5, -5)); OUT(limit(y, 5, 1));
  OUT(x > 100 ? 100 : !(x > 2) ? 2 : x); OUT(!(x <= 100) ? 100 : x < 2 ? 2 : x);
  OUT(MAX(5, MIN(1, x))); OUT(MIN(1, MAX(5, x)));
  OUT(__builtin_fmin(x, y)); OUT(__builtin_fmax(x, y));
  OUT(__builtin_fmin(x, 100)); OUT(__builtin_fmax(3, x));
  OUT(__builtin_fmin(__builtin_fmax(x, 0), 100)); OUT(__builtin_fmax(__builtin_fmin(y, 1), 5));
  OUT(__builtin_isnan(x)); OUT(!__builtin_isnan(x)); OUT(__builtin_isunordered(x, y));
  OUT(MIN(i, j)); OUT(MAX(i, 7)); OUT(MAX(3, MIN(i, 50))); OUT(MIN(50, MAX(j, 3)));
  OUT(MAX(50, MIN(j, 3)));
}
