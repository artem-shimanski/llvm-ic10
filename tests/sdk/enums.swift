import IC10

// Enums and optionals carry doubles as i64, see IC10FloatBits.cpp.

enum State {
  case idle(Double)
  case filling(Int)
  case venting(Double, Bool)
  case off
}

@inline(never) func next(_ state: State, _ x: Double, _ tick: Int) -> State {
  switch state {
  case .idle(let since): return x > since + 10 ? .filling(tick) : .idle(since + 0.25)
  case .filling(let start): return tick - start > 4 ? .venting(x, tick % 2 == 0) : state
  case .venting(let from, let fast): return x < from - (fast ? 8 : 4) ? .off : state
  case .off: return .idle(12.5)
  }
}

var state = State.idle(3.5)
var tick = 0

while true {
  yield()
  tick += 1
  state = next(state, d0.temperature, tick)
  switch state {
  case .idle(let v): d2.mode = 0; d2.setting = v
  case .filling(let n): d2.mode = 1; d2.setting = Double(n)
  case .venting(let v, let fast): d2.mode = fast ? 2 : 3; d2.setting = v
  case .off: d2.mode = 4
  }
}

enum World { static var phase = 0.0 }

@_cdecl("ic10_simulation")
func simulation() {
  World.phase += 1
  let saw = World.phase.truncatingRemainder(dividingBy: 37)
  Sim.d0.temperature = saw * 1.5
  Sim.d1.pressure = 60 - saw
}
