import IC10

/// Fills a tank with hot and cold gas until it has the pressure and temperature
/// that the chip with the recipes asks for.
///
/// d0: gas sensor or pipe analyzer of the tank
/// d1: valve that empties the tank
/// d5: housing of the chip with the recipes
/// Anywhere on the network: the volume pumps "Hot Pump" and "Cold Pump".
struct Dosing: Chip {
  let recipes = Link<Recipes>(d5)
  let hotPump = Device("StructureVolumePump", named: "Hot Pump")
  let coldPump = Device("StructureVolumePump", named: "Cold Pump")
  var isTooHot = false

  mutating func run() {
    while true {
      yield()
      guard let target = recipes.output else {
        hotPump.on = false
        coldPump.on = false
        continue
      }
      d1.open = target.isVenting
      let isFilling = d0.pressure < target.pressure
      // Two limits, so that the pumps do not take turns every tick.
      if d0.temperature > target.temperature + 10 {
        isTooHot = true
      } else if d0.temperature < target.temperature - 10 {
        isTooHot = false
      }
      hotPump.on = isFilling && !isTooHot
      coldPump.on = isFilling && isTooHot
    }
  }
}
