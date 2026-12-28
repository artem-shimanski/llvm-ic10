/* Programs that go wrong; -DCASE picks one. */
#include "ic10.h"

int main(void) {
#if CASE == 1
  store(db, Setting, load(d0, Temperature));
#elif CASE == 2
  store(db, Setting, load(d1, Temprature));
#elif CASE == 3
  for (volatile int i = 0;; i = i + 1)
    ;
#elif CASE == 4
  while (load(db, On) == 0)
    ;
  store(db, Setting, 1);
#elif CASE == 5
  ic10_line("hcf");
#endif
}
