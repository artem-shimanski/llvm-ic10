#include "chips.h"

void Sender::run() {
  for (;;) {
    yield();
    // In memory, right behind the published value.
    history[ticks % 5] += 1;
    if (++ticks < 4)
      continue; // The others must see that there is nothing yet.
    publish(Output{load(d0, Setting), -ticks, short(-ticks), Mode(ticks % 3),
                   ticks % 2 == 1, float(ticks) / 2, {scaled(ticks), 7 + history[0] - history[0]}});
  }
}
