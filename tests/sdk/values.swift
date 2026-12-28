import IC10

// Parts of Swift that need no runtime library.

struct Regulator {
  var gain: Double
  var sum = 0.0

  mutating func step(_ error: Double) -> Double {
    sum += error * 0.125
    return gain * error + sum
  }
}

protocol Sensor { func read() -> Double }
struct Thermometer: Sensor {
  let device: Device
  func read() -> Double { device.temperature }
}
struct Manometer: Sensor {
  let device: Device
  func read() -> Double { device.pressure }
}

func mean<A: Sensor, B: Sensor>(_ a: A, _ b: B) -> Double { (a.read() + b.read()) / 2 }

func threshold(_ x: Double) -> Double? {
  if x > 40 { return 1.5 }
  if x < 5 { return nil }
  return x * 2
}

var regulator = Regulator(gain: 2)
var tick = 0
var last: Double? = nil
var history = (0.0, 0.0, 0.0)

while true {
  yield()
  tick += 1
  let x = mean(Thermometer(device: d0), Manometer(device: d1))
  history = (history.1, history.2, x)
  db.setting = regulator.step(max(history.0, history.2) - 20)
  d3.setting = threshold(x) ?? -1
  if let previous = last { d3.on = x > previous }
  last = threshold(x).map { $0 / 4 }
  d4.setting = Double(Int(x) % 7) + (x / 3).rounded(.down)
  d4.mode = Double((Int32(tick) &* 0x1E37_79B9) >> 28)
  var sum = 0
  for i in 1...4 where i != tick % 4 { sum += i * tick }
  d5.setting = Double(sum)
}

enum World { static var phase = 0.0 }

@_cdecl("ic10_simulation")
func simulation() {
  World.phase += 1
  let saw = World.phase.truncatingRemainder(dividingBy: 37)
  Sim.d0.temperature = saw * 1.5
  Sim.d1.pressure = 60 - saw
}
