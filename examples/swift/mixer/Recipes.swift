import IC10

/// Chooses what is to be mixed. The other chip reads it.
///
/// d0: dial with the number of the recipe, 0 to 3
struct Recipes: Chip {
  struct Output {
    var pressure: Double
    var temperature: Double
    /// Lets the gas out instead.
    var isVenting: Bool
  }

  mutating func run() {
    while true {
      yield()
      switch d0.setting {
      case 1: publish(Output(pressure: 2000, temperature: 1200, isVenting: false))
      case 2: publish(Output(pressure: 5000, temperature: 460, isVenting: false))
      case 3: publish(Output(pressure: 1500, temperature: 1000, isVenting: false))
      default: publish(Output(pressure: 0, temperature: 0, isVenting: true))
      }
    }
  }
}
