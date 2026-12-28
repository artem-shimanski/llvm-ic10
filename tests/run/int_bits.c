#include "test.h"
void test(void) {
  int a = INT(0), b = INT(1);
  unsigned ua = a, ub = b, n = ub & 31;
  OUT(ua & ub);
  OUT(ua | ub);
  OUT(a ^ b);
  OUT(~a);
  OUT(~ua);
  OUT(ua << n);
  OUT(ua >> n);
  OUT(a >> n);
  OUT(ua << 1);
  OUT(ua << 9);
  OUT(ua << 24);
  OUT(ua << 31);
  OUT(ua >> 1);
  OUT(ua >> 31);
  OUT(a >> 31);
  OUT((ua << n) | (ua >> ((32 - n) & 31)));
  OUT((ua >> 8) & 0xff);
  OUT(__builtin_popcount(ua));
  OUT(ua ? __builtin_clz(ua) : 32);
  OUT(ua ? __builtin_ctz(ua) : 32);
  OUT(__builtin_bswap32(ua));
}
