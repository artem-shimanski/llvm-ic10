#include "ic10.h"

// d0: gas sensor. Shows the mean pressure over the last 16 ticks on d1 and
// raises an alarm on d2 while it is out of range. Uses C++ templates and the
// chip stack for the history.

template <int Size> class History {
  double Values[Size] = {};
  double Sum = 0;
  int Next = 0;

public:
  double add(double Value) {
    Sum += Value - Values[Next];
    Values[Next] = Value;
    Next = (Next + 1) % Size;
    return Sum / Size;
  }
};

int main() {
  History<16> Pressure;
  while (true) {
    yield();
    double Mean = Pressure.add(load(d0, Pressure));
    store(d1, Setting, Mean);
    store(d2, On, Mean < 80 || Mean > 120);
  }
}
