#include "test.h"
/* More live values than registers. */
void test(void) {
  int s = INT(0) % 1000;
  int v0 = s + 1, v1 = s * 3, v2 = s - 7, v3 = s ^ 5, v4 = s & 77, v5 = s | 3,
      v6 = s * s, v7 = s + 70, v8 = s - 80, v9 = s * 9, v10 = s ^ 1000,
      v11 = s * 11, v12 = s + 12, v13 = s - 13, v14 = s * 14, v15 = s ^ 15,
      v16 = s + 16, v17 = s * 17, v18 = s - 18, v19 = s + 1900;
  for (int i = 0; i < INT(1) % 7 + 3; ++i) {
    v0 += v19; v1 ^= v18; v2 += v17 % 9; v3 -= v16; v4 += v15 & 31;
    v5 ^= v14; v6 += v13; v7 -= v12; v8 += v11; v9 ^= v10;
    v19 += i; v18 -= v0 % 5; v17 += 3; v16 ^= i; v15 += v1 % 3;
    v14 -= 1; v13 += v2 % 7; v12 += 2; v11 ^= 6; v10 += v3 % 11;
  }
  OUT(v0); OUT(v1); OUT(v2); OUT(v3); OUT(v4); OUT(v5); OUT(v6); OUT(v7);
  OUT(v8); OUT(v9); OUT(v10); OUT(v11); OUT(v12); OUT(v13); OUT(v14);
  OUT(v15); OUT(v16); OUT(v17); OUT(v18); OUT(v19);
}
