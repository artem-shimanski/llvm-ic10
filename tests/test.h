/* The same test runs on the chip and natively. IN(0..3) are the inputs, OUT
 * reports a result, and the runner compares the two sequences. */
#ifdef __cplusplus
#define TEST_LINKAGE extern "C"
#else
#define TEST_LINKAGE
#endif

#ifdef __ic10__
#define IN(n)                                                                  \
  __extension__({                                                              \
    double v_;                                                                 \
    __asm__ volatile("l %0 d" #n " Setting" : "=r"(v_));                       \
    v_;                                                                        \
  })
#define OUT(v) __asm__ volatile("s db Setting %0" : : "rF"((double)(v)))
TEST_LINKAGE void test(void);
int main(void) { test(); }
#else
#include <stdio.h>
#include <stdlib.h>
static double inputs_[4];
#define IN(n) inputs_[n]
#define OUT(v) printf("%a\n", (double)(v))
TEST_LINKAGE void test(void);
int main(int argc, char **argv) {
  for (int i = 1; i + 3 < argc; i += 4) {
    for (int j = 0; j < 4; ++j)
      inputs_[j] = strtod(argv[i + j], 0);
    test();
    printf("end\n");
  }
}
#endif
#define INT(n) ((int)IN(n))
#define UINT(n) ((unsigned)INT(n))
