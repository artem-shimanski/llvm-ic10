#include "test.h"
__attribute__((noinline)) static int f(int x) {
  switch (x) {
  case 0: return 10; case 1: return 21; case 2: return 35; case 3: return 4;
  case 4: return 99; case 5: return -5; case 9: return 1; case 100: return 2;
  default: return x > 0 ? 7 : -7;
  }
}
void test(void) {
  for (int i = -2; i < 12; ++i) OUT(f(i));
  OUT(f(100)); OUT(f(INT(0)));
  switch (UINT(1) & 7) {
  case 0: OUT(1); /* fall through */
  case 3: OUT(2); break;
  case 6: OUT(3); break;
  case 7: OUT(4);
  }
}
