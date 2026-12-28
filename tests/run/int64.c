#include "test.h"
static void out64(unsigned long long v) {
  OUT((unsigned)v);
  OUT((unsigned)(v >> 32));
}
void test(void) {
  long long a = INT(0), b = INT(1);
  unsigned long long ua = (unsigned long long)UINT(0) << 32 | UINT(1);
  out64(a + b);
  out64(ua - b);
  out64(a * b);
  out64(ua * 12345u);
  out64(ua << 5);
  out64(ua >> 7);
  out64(a >> 3);
  out64(ua ^ a);
  OUT(ua > (unsigned long long)b);
  OUT(a < b);
  OUT((double)(a * b));
  OUT((double)ua);
  out64((long long)(IN(0) * 1e9));
  out64((unsigned long long)(__builtin_fabs(IN(1)) * 1.5e9));
}
