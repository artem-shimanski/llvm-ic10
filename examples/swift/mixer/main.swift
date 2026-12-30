import IC10

// The world around the chips, for runs without the game:
//
//     python3 sdk/sim.py examples/swift/mixer
//
// This file does not get into the programs for the game.

let recipes = Sim.chip(Recipes.self)
let dosing = Sim.chip(Dosing.self)
_ = Sim.chip(Display.self)
Sim.connect(dosing.d5, recipes.db)

let hotPump = Sim.add("StructureVolumePump", name: "Hot Pump")
let coldPump = Sim.add("StructureVolumePump", name: "Cold Pump")
let display = Sim.add("StructureConsoleLED5", name: "Target")
hotPump.on = false
coldPump.on = false

struct Tank {
  var amount = 1.0
  var temperature = 300.0
  var pressure: Double { amount * temperature }

  mutating func add(_ added: Double, at kelvin: Double) {
    temperature = (amount * temperature + added * kelvin) / (amount + added)
    amount += added
  }
}
var tank = Tank()

Sim.run(ticks: 600) {
  if hotPump.on { tank.add(0.1, at: 2400) }
  if coldPump.on { tank.add(0.1, at: 300) }
  if dosing.d1.open { tank.amount = max(tank.amount * 0.8, 0.01) }
  dosing.d0.pressure = tank.pressure
  dosing.d0.temperature = tank.temperature

  // Every recipe gets 150 ticks and has to be ready at the end of them.
  let recipe = Sim.ticks / 150 + 1
  recipes.d0.setting = Double(recipe % 4)
  if Sim.ticks % 150 == 149 && recipe < 3 {
    Sim.check(abs(tank.temperature - (recipe == 1 ? 1200 : 460)) < 40, "wrong temperature")
    Sim.check(tank.pressure >= (recipe == 1 ? 2000 : 5000), "too little gas")
  }
}
