#include "test.h"
void test(void) {
  int a = INT(0), b = INT(1);
  unsigned ua = a, ub = b;
  OUT(ua + ub);
  OUT(ua - ub);
  OUT(ua * ub);
  OUT((int)(ua * ub));
  OUT(ua * 16777619u);
  OUT(ua * 7u);
  OUT(-ua);
  if (b != 0 && !(a == (-2147483647 - 1) && b == -1)) {
    OUT(a / b);
    OUT(a % b);
    OUT(ua / ub);
    OUT(ua % ub);
  }
  OUT(a / 7);
  OUT(a % 7);
  OUT(a / -8);
  OUT(a % 8);
  OUT(ua / 10u);
  OUT(ua % 10u);
  OUT(ua / 1u);
  OUT(ua % 16u);
  OUT((a >> 1) + (b >> 1));
}
