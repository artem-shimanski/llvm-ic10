import IC10

let first = Sim.chip(Sender.self, named: "Sender 1")
let second = Sim.chip(
  Sender.self, named: "Sender 2", housing: "StructureCircuitHousingCompact")
let receiver = Sim.chip(Receiver.self)
let names = Sim.chip(Names.self)
Sim.connect(receiver.d5, nil)
let lamp = Sim.add("StructureWallLight", name: "Lamp")
lamp.on = false
lamp.setting = 0

Sim.run(ticks: 40) {
  if Sim.ticks == 10 { Sim.connect(receiver.d5, first.db) }
  first.d0.setting = 100.5 + Double(Sim.ticks)
  second.d0.setting = 200.5 + Double(Sim.ticks)
}

let count = -Int(receiver.d0["Count"])
Sim.check(count == 39 || count == 38, "count")
Sim.check(receiver.d0["Number"] == 100.5 + Double(count), "number")
Sim.check(receiver.d0["Odd"] == Double(count % 2), "odd")
Sim.check(receiver.d0.mode == (count % 3 == 1 ? 1 : 0), "mode")
Sim.check(receiver.d1.setting == receiver.d0["Number"] * 10 + 7, "pair")
Sim.check(receiver.d1["Compact"] >= 238.5, "compact")
Sim.check(receiver.d1["Missing"] == 1, "missing")
Sim.check(lamp["Color"] == 3 && names.d0["Nobody"] == 0 && names.d0["Value"] == 1, "names")
