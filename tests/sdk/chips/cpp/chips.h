#pragma once
#include "ic10.h"

enum class Mode : unsigned char { Idle, Fill, Vent };

struct Sender : Chip {
  // Every kind of field that can be published.
  struct Output {
    double number;
    int count;
    short small;
    Mode mode;
    bool odd;
    float half;
    double list[2];
  };
  int ticks = 0;
  double history[5] = {};
  void run();
};

double scaled(double x);

// Shows on its ports what it reads. A class may be complete in a header.
struct Receiver : Chip {
  Link<Sender> byPort{5};
  Link<Sender> byName{"Sender 1"};
  Link<Sender> missing{"Nobody"};

  void run() {
    for (;;) {
      yield();
      if (auto value = byPort.output()) {
        store(d0, Number, value->number);
        store(d0, Count, value->count);
        store(d0, Small, value->small);
        store(d0, Mode, value->mode == Mode::Fill);
        store(d0, Odd, value->odd);
        store(d0, Half, value->half);
      } else {
        store(d0, Number, -1);
      }
      auto value = byName.output();
      store(d1, Setting, value ? value->list[0] + value->list[1] : -1);
      store(d1, Missing, !missing.output());
    }
  }
};
