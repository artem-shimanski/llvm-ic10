import IC10

// Advanced furnace, heated by mixing hot and cold gas from two tanks.
//
// d0: advanced furnace; its output goes to a tank for the used gas
// d1: volume pump of the hot gas  \ both of the same kind, turbo or not, and
// d2: volume pump of the cold gas / into one pipe (up to 100 L) to the furnace
// d3: tank or pipe analyzer with the hot gas, about 2400 K
// d4: tank or pipe analyzer with the cold gas, about 300 K
// d5: dial with the number of the alloy, from 0 to 10
//
//   0 stop       3 electrum     6 inconel     9 waspaloy
//   1 steel      4 invar        7 hastelloy  10 stellite
//   2 solder     5 constantan   8 astroloy
//
// Setting of the chip's housing shows what it does: 0 stopped, 1 adding gas or
// holding, 2 letting gas out, 3 giving out ingots, 4 a tank is empty, or not hot
// or cold enough, 5 pressure too high.

/// Pressure and temperature to aim for in one number: kPa + K * kelvin.
let kelvin = 0.0001
var target = 0.0
var ingot = 0.0
var reagents = 0.0
/// Ticks without new ore and new gas.
var calm = 0.0

d0.on = true
d1.on = true
d2.on = true
d0["SettingInput"] = 100

while true {
  yield()
  let molten = d0.reagents - reagents
  reagents += molten
  calm = molten > 0 ? 0 : calm + 1

  let dial = d5.setting
  // The pressure is near the lower limit, as every addition of gas raises it.
  target = 0
  if dial == 1 { target = 2000 + 1200 * kelvin; ingot = hash("ItemSteelIngot") }
  if dial == 2 { target = 5000 + 460 * kelvin; ingot = hash("ItemSolderIngot") }
  if dial == 3 { target = 1500 + 1000 * kelvin; ingot = hash("ItemElectrumIngot") }
  if dial == 4 { target = 18700 + 1350 * kelvin; ingot = hash("ItemInvarIngot") }
  if dial == 5 { target = 21000 + 1200 * kelvin; ingot = hash("ItemConstantanIngot") }
  if dial == 6 { target = 23650 + 750 * kelvin; ingot = hash("ItemInconelIngot") }
  if dial == 7 { target = 26500 + 985 * kelvin; ingot = hash("ItemHastelloyIngot") }
  if dial == 8 { target = 31500 + 1300 * kelvin; ingot = hash("ItemAstroloyIngot") }
  if dial == 9 { target = 52000 + 600 * kelvin; ingot = hash("ItemWaspaloyIngot") }
  if dial == 10 { target = 12000 + 1950 * kelvin; ingot = hash("ItemStelliteIngot") }

  // All of this happens within a tick, so the devices see only the last value.
  d1.setting = 0
  d2.setting = 0
  d0["SettingOutput"] = 0
  db.setting = 0

  let pressure = d0.pressure
  if pressure > 57_000 {
    d0["SettingOutput"] = 100
    db.setting = 5
    continue
  }
  if target == 0 { continue }

  let goalP = target.rounded(.down)
  let goalT = (target - goalP) / kelvin
  let hotT = d3.temperature
  let coldT = d4.temperature
  let coldP = d4.pressure
  // An empty tank has 0 K, too.
  if hotT - goalT < 50 || goalT - coldT < 50 || coldP < 100 {
    db.setting = 4
    continue
  }

  // Amounts of gas are P / T here: moles without the factor V / R, which is the
  // same for all of them.
  let amount = pressure / (d0.temperature + 0.001)
  let goal = goalP / goalT
  let missing = goal - amount
  // The pressure that is missing, and how much of it either gas is to bring.
  let rise = goalP - pressure
  let hotPart = (rise - missing * coldT) / (hotT - coldT) * hotT
  let coldPart = rise - hotPart

  let valid = d0.recipeHash * d0.mode == ingot
  let ready = valid && calm > 10
  d0.open = ready
  db.setting = ready ? 3 : 1

  let worst = min(hotPart, coldPart)
  if worst < -0.01 * goalP && !valid {
    // No addition leads to the goal. Let some gas out until one does.
    if calm > 10 {
      d0["SettingOutput"] = min(-500 * worst / pressure, 100)
      db.setting = 2
    }
    continue
  }
  if rise < 0 { continue }
  // If only one gas is of use, it still must not lift the pressure too high.
  let coldRise = max(min(coldPart, rise), 0)
  let coldLitres = coldRise / coldP
  let hotLitres = (rise - coldRise) / d3.pressure
  // An eighth of what is missing: gas in the pipe is not seen yet. If a pump
  // cannot do that, both slow down by the same factor.
  let rate = min(d1.maximum / max(hotLitres, coldLitres), 125)
  d1.setting = hotLitres * rate
  d2.setting = coldLitres * rate
  if !valid { calm = 0 }
}

// MARK: - A simple furnace for runs without the game: sdk/sim.py --ticks 6000
//
// Makes the ten alloys one after another. Gases have equal heat capacities, ore
// melts slowly, cools the furnace and gives off gas, and some heat is lost. The
// real furnace differs in the numbers.

/// An amount of gas: moles, and moles * kelvin.
struct Gas {
  var n = 0.0
  var heat = 0.0
  var temperature: Double { n > 0 ? heat / n : 0 }
  func pressure(_ litres: Double) -> Double { heat * 8.3144 / litres }
  mutating func take(_ share: Double) -> Gas {
    let part = Gas(n: n * share, heat: heat * share)
    n -= part.n
    heat -= part.heat
    return part
  }
  mutating func add(_ gas: Gas) {
    n += gas.n
    heat += gas.heat
  }
}

enum World {
  static var furnace = Gas()
  static var pipe = Gas()
  static var hot = Gas(n: 50_000, heat: 50_000 * 2400)
  static var cold = Gas(n: 200_000, heat: 200_000 * 300)
  static var alloy = 1
  static var ore = 200.0
  static var reagents = 0.0
  static var ticks = 0
  static var vented = 0.0
  static var used = 0.0
}

/// The limits of the alloys from the wiki, in kPa and K.
func limits(_ alloy: Int) -> (Double, Double, Double, Double, Double) {
  switch alloy {
  case 1: return (1000, 60_000, 900, 100_000, hash("ItemSteelIngot"))
  case 2: return (1000, 60_000, 350, 550, hash("ItemSolderIngot"))
  case 3: return (800, 2400, 600, 100_000, hash("ItemElectrumIngot"))
  case 4: return (18_000, 20_000, 1200, 1500, hash("ItemInvarIngot"))
  case 5: return (20_000, 60_000, 1000, 10_000, hash("ItemConstantanIngot"))
  case 6: return (23_500, 24_000, 600, 900, hash("ItemInconelIngot"))
  case 7: return (25_000, 30_000, 950, 1000, hash("ItemHastelloyIngot"))
  case 8: return (30_000, 40_000, 1000, 2000, hash("ItemAstroloyIngot"))
  case 9: return (50_000, 60_000, 400, 800, hash("ItemWaspaloyIngot"))
  default: return (10_000, 20_000, 1800, 2500, hash("ItemStelliteIngot"))
  }
}

@_cdecl("ic10_simulation")
func simulation() {
  // A share of a turbo pump's litres in a tank of 50,000 L, a pipe that empties
  // into the furnace a tick later, and a furnace of 1000 L.
  World.furnace.add(World.pipe.take(Sim.d0["SettingInput"] / 100))
  let hot = World.hot.take(Sim.d1.setting / 50_000)
  let cold = World.cold.take(Sim.d2.setting / 50_000)
  World.pipe.add(hot)
  World.pipe.add(cold)
  World.used += hot.n + cold.n
  World.vented += World.furnace.take(Sim.d0["SettingOutput"] / 1000).n
  World.furnace.heat *= 0.9998

  let (minP, maxP, minT, maxT, ingot) = limits(World.alloy)
  World.ticks += 1
  if World.ticks > 200 && World.ore > 0 {
    World.ore -= 5
    World.reagents += 5
    World.furnace.add(Gas(n: 5, heat: 5 * 100))
  }
  let p = World.furnace.pressure(1000)
  let t = World.furnace.temperature
  let valid = p >= minP && p <= maxP && t >= minT && t <= maxT
  Sim.check(p < 60_000, "the furnace has exploded")
  if Sim.d0.open {
    Sim.check(World.ore == 0 && valid, "a spoiled alloy")
    World.reagents = max(World.reagents - 20, 0)
    if World.reagents == 0 {
      if World.alloy == 10 { World.alloy = 0 }
      World.alloy += 1
      World.ore = 200
      World.ticks = 0
    }
  }
  Sim.check(World.ticks < 1500, "an alloy takes too long")

  Sim.d0.pressure = p
  Sim.d0.temperature = t
  Sim.d0.reagents = World.reagents
  Sim.d0.recipeHash = World.ore == 0 && World.reagents > 0 ? ingot : 0
  Sim.d0.mode = valid ? 1 : 0
  Sim.d1.maximum = 100
  Sim.d3.temperature = World.hot.temperature
  Sim.d3.pressure = World.hot.pressure(50_000)
  Sim.d4.temperature = World.cold.temperature
  Sim.d4.pressure = World.cold.pressure(50_000)
  Sim.d5.setting = Double(World.alloy)
}
