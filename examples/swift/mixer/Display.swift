import IC10

/// Shows the pressure that is wanted on the display "Target".
/// It needs no port: the chip with the recipes is found by its name.
struct Display: Chip {
  let recipes = Link<Recipes>(named: "Recipes")
  let display = Device("StructureConsoleLED5", named: "Target")

  mutating func run() {
    while true {
      yield()
      display.setting = recipes.output?.pressure ?? -1
    }
  }
}
