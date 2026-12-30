#include "chips.h"

int main() {
  sim_chip *Sends = sim_add_chip<Sender>("Sender 1");
  sim_chip *Receives = sim_add_chip<Receiver>("Receiver");
  sim_connect(sim_port(Receives, d5), 0);
  SIM_RUN(40) {
    if (sim_ticks() == 10)
      sim_connect(sim_port(Receives, d5), sim_port(Sends, db));
    sim_set(sim_port(Sends, d0), Setting, 100.5 + sim_ticks());
  }
  sim_device *Out = sim_port(Receives, d0);
  int Count = -sim_get(Out, Count);
  SIM_CHECK(Count == 39 || Count == 38);
  SIM_CHECK(sim_get(Out, Small) == -Count);
  SIM_CHECK(sim_get(Out, Odd) == Count % 2);
  SIM_CHECK(sim_get(Out, Mode) == (Count % 3 == 1));
  SIM_CHECK(sim_get(Out, Half) == Count / 2.0);
  SIM_CHECK(sim_get(Out, Number) == 100.5 + Count);
  SIM_CHECK(sim_get(sim_port(Receives, d1), Missing) == 1);
}
