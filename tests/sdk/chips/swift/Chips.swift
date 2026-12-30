import IC10

enum Mode { case idle, fill, vent }

func scaled(_ x: Double) -> Double { x * 10 }

struct Sender: Chip {
  struct Pair { var first, second: Double }
  // Every kind of field that can be published.
  struct Output {
    var number: Double
    var count: Int
    var mode: Mode
    var isOdd: Bool
    var pair: Pair
  }
  var ticks = 0

  mutating func run() {
    while true {
      yield()
      ticks += 1
      if ticks < 4 { continue }  // The others must see that there is nothing yet.
      publish(
        Output(
          number: d0.setting, count: -ticks,
          mode: ticks % 3 == 0 ? .idle : ticks % 3 == 1 ? .fill : .vent,
          isOdd: ticks % 2 == 1, pair: Pair(first: scaled(d0.setting), second: 7)))
    }
  }
}

/// Shows on its ports what it reads.
struct Receiver: Chip {
  let byPort = Link<Sender>(d5)
  let byName = Link<Sender>(named: "Sender 1")
  let compact = Link<Sender>(named: "Sender 2", housing: "StructureCircuitHousingCompact")
  let missing = Link<Sender>(named: "Nobody")

  mutating func run() {
    while true {
      yield()
      if let value = byPort.output {
        d0["Number"] = value.number
        d0["Count"] = Double(value.count)
        d0.mode = value.mode == .fill ? 1 : 0
        d0["Odd"] = value.isOdd ? 1 : 0
      } else {
        d0["Number"] = -1
      }
      d1.setting = byName.output.map { $0.pair.first + $0.pair.second } ?? -1
      d1["Compact"] = compact.output?.number ?? -1
      d1["Missing"] = missing.output == nil ? 1 : 0
    }
  }
}

/// Devices by name, with every kind of access.
struct Names: Chip {
  let lamp = Device("StructureWallLight", named: "Lamp")
  let nobody = Device("StructureWallLight", named: "Nobody")

  mutating func run() {
    while true {
      yield()
      lamp.on = !lamp.on
      lamp.setting = lamp[.on] + 1
      lamp["Color"] = lamp.isConnected ? 3 : 4
      nobody.on = true
      d0["Nobody"] = nobody.isConnected ? 1 : 0
      d0["Value"] = nobody.setting.isNaN ? 1 : 0
      for i in 0..<2 { Device(port: i + 1).setting = Double(i) }
    }
  }
}
