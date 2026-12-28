#include "test.h"
__attribute__((noinline)) static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
__attribute__((noinline)) static double mix(double a, int b, double c, int d, double e, int f, double g, int h) {
  return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8;
}
__attribute__((noinline)) static int inc(int x) { return x + 1; }
__attribute__((noinline)) static int dbl(int x) { return x * 2; }
__attribute__((noinline)) static int apply(int (*f)(int), int x) { return f(x) + f(x + 1); }
__attribute__((noinline)) static void swap(double *a, double *b) { double t = *a; *a = *b; *b = t; }
static unsigned gcd(unsigned a, unsigned b) { return b ? gcd(b, a % b) : a; }
void test(void) {
  int a = INT(0) % 10000, b = INT(1) % 10000;
  OUT(fib(9));
  double x = a, y = b;
  OUT(mix(a, b, a + 1, b + 1, a + 2, b + 2, a + 3, b + 3));
  swap(&x, &y);
  OUT(x); OUT(y);
  OUT(apply(a & 1 ? inc : dbl, b));
  OUT(gcd(a < 0 ? -a : a, b < 0 ? -b : b));
}
