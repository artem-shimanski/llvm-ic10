import IC10

// d0: gas sensor, d1: heater, d2: cooler. Keeps 18..25 C with hysteresis.

func celsius(_ kelvin: Double) -> Double { kelvin - 273.15 }

var heating = false
var cooling = false

while true {
  yield()
  let t = celsius(d0.temperature)
  if t < 18 {
    heating = true
  } else if t > 20 {
    heating = false
  }
  if t > 25 {
    cooling = true
  } else if t < 22 {
    cooling = false
  }
  d1.on = heating
  d2.on = cooling
}

// A cold day for a run without the game: sdk/sim.py examples/swift/thermostat.swift
enum World {
  static var room = 290.0
}

@_cdecl("ic10_simulation")
func simulation() {
  World.room += 0.1 * Sim.d1[.on] - 0.1 * Sim.d2[.on] - 0.02
  Sim.d0.temperature = World.room
}
