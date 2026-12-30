/* The same with the flag that uses one instruction for each. It may change the
 * result for NaN, so there is none. */
/* flags: -mllvm -ic10-fast-minmax */
/* instructions: min max clamp !select */
#include "test.h"
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
void test(void) {
  double x = IN(2), y = IN(3);
  if (x != x || y != y) return;
  OUT(MIN(x, y)); OUT(MAX(x, y)); OUT(x <= y ? x : y); OUT(!(x < y) ? x : y);
  OUT(MIN(100, x)); OUT(MAX(0, x)); OUT(!(x > 5) ? x : 5);
  OUT(MAX(0, MIN(100, x))); OUT(y < 0 ? 0 : y > 100 ? 100 : y); OUT(MAX(5, MIN(1, x)));
  OUT(__builtin_fmin(x, y)); OUT(__builtin_fmax(3, x));
  OUT(__builtin_fmin(__builtin_fmax(x, 0), 100)); OUT(MAX(y, MIN(x, 100)));
}
