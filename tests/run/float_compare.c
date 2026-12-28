#include "test.h"
static int branches(double x, double y) {
  int r = 0;
  if (x < y) r += 1;
  if (!(x < y)) r += 2;
  if (x <= y) r += 4;
  if (!(x >= y)) r += 8;
  if (x == y) r += 16;
  if (x != y) r += 32;
  if (__builtin_isnan(x)) r += 64;
  if (!__builtin_isnan(y)) r += 128;
  if (__builtin_isunordered(x, y)) r += 256;
  if (__builtin_islessgreater(x, y)) r += 512;
  return r;
}
void test(void) {
  double x = IN(2), y = IN(3);
  OUT(branches(x, y));
  OUT(x < y); OUT(x <= y); OUT(x > y); OUT(x >= y); OUT(x == y); OUT(x != y);
  OUT(!(x < y)); OUT(!(x <= y)); OUT(!(x > y)); OUT(!(x >= y));
  if (x < y) OUT(1); else OUT(2);
  if (!(x <= y)) OUT(3); else OUT(4);
  if (!(x > y)) OUT(5);
  for (int i = 0; i < 9 && x > y; ++i) { x = x / 2 - 3; OUT(6); if (__builtin_isinf(x)) break; }
  OUT(x < y ? 1.5 : y > 0 ? 2.5 : 3.5);
}
