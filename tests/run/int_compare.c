#include "test.h"
static int branchy(int a, int b, unsigned ua, unsigned ub) {
  int r = 0;
  if (a < b) r |= 1; else r |= 2;
  if (ua < ub) OUT(1);
  if (ua <= ub) OUT(2);
  if (a >= b) OUT(3);
  if (a == b) OUT(4);
  if (ua > 100u) OUT(5);
  if (a > 100 && b < 5) OUT(6);
  return r;
}
void test(void) {
  int a = INT(0), b = INT(1);
  unsigned ua = a, ub = b;
  OUT(a < b); OUT(a <= b); OUT(a > b); OUT(a >= b); OUT(a == b); OUT(a != b);
  OUT(ua < ub); OUT(ua <= ub); OUT(ua > ub); OUT(ua >= ub);
  OUT(ua < 10u);
  OUT(a < 0 ? -(unsigned)a : ua);
  OUT(ua > ub ? ua : ub);
  OUT(a > b ? a : b);
  OUT(!a);
  OUT(branchy(a, b, ua, ub));
}
