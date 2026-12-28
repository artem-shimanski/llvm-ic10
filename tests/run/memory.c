#include "test.h"
struct item { char tag; double value; short n; int more[2]; };
static int table[6] = {5, -3, 0, 12, 7, 1};
static const double weights[3] = {0.5, 0.25, -2};
static struct item items[2] = {{'a', 1.5, 7, {1, 2}}, {'b', -2.5, -8, {3, 4}}};
static int *cursor = &table[2];
static char text[] = "abc";
static int zeros[4];
__attribute__((noinline)) static void sort(int *p, int n) {
  for (int i = 1; i < n; ++i)
    for (int j = i; j > 0 && p[j - 1] > p[j]; --j) {
      int t = p[j];
      p[j] = p[j - 1];
      p[j - 1] = t;
    }
}
__attribute__((noinline)) static struct item pick(int i) { return items[i & 1]; }
__attribute__((noinline)) static double use(struct item it) {
  return it.tag + it.value * it.n + it.more[1];
}
void test(void) {
  int local[5];
  for (int i = 0; i < 5; ++i) local[i] = (INT(0) % 100) * (i - 2) * (i - 3);
  sort(local, 5);
  sort(table, 6);
  for (int i = 0; i < 5; ++i) OUT(local[i]);
  for (int i = 0; i < 6; ++i) OUT(table[i]);
  OUT(*cursor); OUT(cursor - table);
  OUT(weights[INT(1) & 1] + weights[2]);
  struct item a = pick(INT(0)), b = a;
  b.n += 1; b.more[1] = INT(1) % 1000;
  OUT(a.tag); OUT(a.value); OUT(a.n); OUT(use(a)); OUT(use(b));
  for (char *p = text; *p; ++p) OUT(*p);
  for (int i = 0; i < 4; ++i) { OUT(zeros[i]); }
  int fill[6];
  for (int i = 0; i < 6; ++i) fill[i] = -1;
  fill[INT(1) & 3] = 9;
  int sum = 0;
  for (int i = 0; i < 6; ++i) sum += fill[i];
  OUT(sum);
}
