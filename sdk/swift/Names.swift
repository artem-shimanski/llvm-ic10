// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Names of logic types and properties for them. For a name that is not here use
// a string: d0["Temperature"].
//
// Properties that are switches are Bool. Their number is d0[.on].

extension LogicType {
  public static var on: LogicType { @_transparent get { "On" } }
  public static var open: LogicType { @_transparent get { "Open" } }
  public static var lock: LogicType { @_transparent get { "Lock" } }
  public static var error: LogicType { @_transparent get { "Error" } }
  public static var power: LogicType { @_transparent get { "Power" } }
  public static var activate: LogicType { @_transparent get { "Activate" } }
  public static var mode: LogicType { @_transparent get { "Mode" } }
  public static var setting: LogicType { @_transparent get { "Setting" } }
  public static var idle: LogicType { @_transparent get { "Idle" } }
  public static var powerActual: LogicType { @_transparent get { "PowerActual" } }
  public static var powerPotential: LogicType { @_transparent get { "PowerPotential" } }
  public static var powerRequired: LogicType { @_transparent get { "PowerRequired" } }
  public static var requiredPower: LogicType { @_transparent get { "RequiredPower" } }
  public static var powerGeneration: LogicType { @_transparent get { "PowerGeneration" } }
  public static var charge: LogicType { @_transparent get { "Charge" } }
  public static var ratio: LogicType { @_transparent get { "Ratio" } }
  public static var quantity: LogicType { @_transparent get { "Quantity" } }
  public static var maximum: LogicType { @_transparent get { "Maximum" } }
  public static var temperature: LogicType { @_transparent get { "Temperature" } }
  public static var pressure: LogicType { @_transparent get { "Pressure" } }
  public static var pressureSetting: LogicType { @_transparent get { "PressureSetting" } }
  public static var pressureInternal: LogicType { @_transparent get { "PressureInternal" } }
  public static var pressureExternal: LogicType { @_transparent get { "PressureExternal" } }
  public static var temperatureSetting: LogicType { @_transparent get { "TemperatureSetting" } }
  public static var temperatureExternal: LogicType { @_transparent get { "TemperatureExternal" } }
  public static var totalMoles: LogicType { @_transparent get { "TotalMoles" } }
  public static var volume: LogicType { @_transparent get { "Volume" } }
  public static var ratioOxygen: LogicType { @_transparent get { "RatioOxygen" } }
  public static var ratioNitrogen: LogicType { @_transparent get { "RatioNitrogen" } }
  public static var ratioCarbonDioxide: LogicType { @_transparent get { "RatioCarbonDioxide" } }
  public static var ratioVolatiles: LogicType { @_transparent get { "RatioVolatiles" } }
  public static var ratioPollutant: LogicType { @_transparent get { "RatioPollutant" } }
  public static var ratioWater: LogicType { @_transparent get { "RatioWater" } }
  public static var horizontal: LogicType { @_transparent get { "Horizontal" } }
  public static var vertical: LogicType { @_transparent get { "Vertical" } }
  public static var horizontalRatio: LogicType { @_transparent get { "HorizontalRatio" } }
  public static var verticalRatio: LogicType { @_transparent get { "VerticalRatio" } }
  public static var solarAngle: LogicType { @_transparent get { "SolarAngle" } }
  public static var positionX: LogicType { @_transparent get { "PositionX" } }
  public static var positionY: LogicType { @_transparent get { "PositionY" } }
  public static var positionZ: LogicType { @_transparent get { "PositionZ" } }
  public static var velocityMagnitude: LogicType { @_transparent get { "VelocityMagnitude" } }
  public static var prefabHash: LogicType { @_transparent get { "PrefabHash" } }
  public static var nameHash: LogicType { @_transparent get { "NameHash" } }
  public static var referenceId: LogicType { @_transparent get { "ReferenceId" } }
  public static var recipeHash: LogicType { @_transparent get { "RecipeHash" } }
  public static var requestHash: LogicType { @_transparent get { "RequestHash" } }
  public static var completionRatio: LogicType { @_transparent get { "CompletionRatio" } }
  public static var importCount: LogicType { @_transparent get { "ImportCount" } }
  public static var exportCount: LogicType { @_transparent get { "ExportCount" } }
  public static var reagents: LogicType { @_transparent get { "Reagents" } }
  public static var clearMemory: LogicType { @_transparent get { "ClearMemory" } }
  public static var harvest: LogicType { @_transparent get { "Harvest" } }
  public static var plant: LogicType { @_transparent get { "Plant" } }
  public static var output: LogicType { @_transparent get { "Output" } }
  public static var filtration: LogicType { @_transparent get { "Filtration" } }
  public static var airRelease: LogicType { @_transparent get { "AirRelease" } }
  public static var color: LogicType { @_transparent get { "Color" } }
  public static var elevatorLevel: LogicType { @_transparent get { "ElevatorLevel" } }
  public static var elevatorSpeed: LogicType { @_transparent get { "ElevatorSpeed" } }
}

extension LogicValues {
  public var on: Bool {
    @_transparent get { self[.on] != 0 }
    @_transparent nonmutating set { self[.on] = newValue ? 1 : 0 }
  }
  public var open: Bool {
    @_transparent get { self[.open] != 0 }
    @_transparent nonmutating set { self[.open] = newValue ? 1 : 0 }
  }
  public var lock: Bool {
    @_transparent get { self[.lock] != 0 }
    @_transparent nonmutating set { self[.lock] = newValue ? 1 : 0 }
  }
  public var error: Bool {
    @_transparent get { self[.error] != 0 }
    @_transparent nonmutating set { self[.error] = newValue ? 1 : 0 }
  }
  public var power: Bool {
    @_transparent get { self[.power] != 0 }
    @_transparent nonmutating set { self[.power] = newValue ? 1 : 0 }
  }
  public var activate: Bool {
    @_transparent get { self[.activate] != 0 }
    @_transparent nonmutating set { self[.activate] = newValue ? 1 : 0 }
  }
  public var mode: Double {
    @_transparent get { self[.mode] }
    @_transparent nonmutating set { self[.mode] = newValue }
  }
  public var setting: Double {
    @_transparent get { self[.setting] }
    @_transparent nonmutating set { self[.setting] = newValue }
  }
  public var idle: Bool {
    @_transparent get { self[.idle] != 0 }
    @_transparent nonmutating set { self[.idle] = newValue ? 1 : 0 }
  }
  public var powerActual: Double {
    @_transparent get { self[.powerActual] }
    @_transparent nonmutating set { self[.powerActual] = newValue }
  }
  public var powerPotential: Double {
    @_transparent get { self[.powerPotential] }
    @_transparent nonmutating set { self[.powerPotential] = newValue }
  }
  public var powerRequired: Double {
    @_transparent get { self[.powerRequired] }
    @_transparent nonmutating set { self[.powerRequired] = newValue }
  }
  public var requiredPower: Double {
    @_transparent get { self[.requiredPower] }
    @_transparent nonmutating set { self[.requiredPower] = newValue }
  }
  public var powerGeneration: Double {
    @_transparent get { self[.powerGeneration] }
    @_transparent nonmutating set { self[.powerGeneration] = newValue }
  }
  public var charge: Double {
    @_transparent get { self[.charge] }
    @_transparent nonmutating set { self[.charge] = newValue }
  }
  public var ratio: Double {
    @_transparent get { self[.ratio] }
    @_transparent nonmutating set { self[.ratio] = newValue }
  }
  public var quantity: Double {
    @_transparent get { self[.quantity] }
    @_transparent nonmutating set { self[.quantity] = newValue }
  }
  public var maximum: Double {
    @_transparent get { self[.maximum] }
    @_transparent nonmutating set { self[.maximum] = newValue }
  }
  public var temperature: Double {
    @_transparent get { self[.temperature] }
    @_transparent nonmutating set { self[.temperature] = newValue }
  }
  public var pressure: Double {
    @_transparent get { self[.pressure] }
    @_transparent nonmutating set { self[.pressure] = newValue }
  }
  public var pressureSetting: Double {
    @_transparent get { self[.pressureSetting] }
    @_transparent nonmutating set { self[.pressureSetting] = newValue }
  }
  public var pressureInternal: Double {
    @_transparent get { self[.pressureInternal] }
    @_transparent nonmutating set { self[.pressureInternal] = newValue }
  }
  public var pressureExternal: Double {
    @_transparent get { self[.pressureExternal] }
    @_transparent nonmutating set { self[.pressureExternal] = newValue }
  }
  public var temperatureSetting: Double {
    @_transparent get { self[.temperatureSetting] }
    @_transparent nonmutating set { self[.temperatureSetting] = newValue }
  }
  public var temperatureExternal: Double {
    @_transparent get { self[.temperatureExternal] }
    @_transparent nonmutating set { self[.temperatureExternal] = newValue }
  }
  public var totalMoles: Double {
    @_transparent get { self[.totalMoles] }
    @_transparent nonmutating set { self[.totalMoles] = newValue }
  }
  public var volume: Double {
    @_transparent get { self[.volume] }
    @_transparent nonmutating set { self[.volume] = newValue }
  }
  public var ratioOxygen: Double {
    @_transparent get { self[.ratioOxygen] }
    @_transparent nonmutating set { self[.ratioOxygen] = newValue }
  }
  public var ratioNitrogen: Double {
    @_transparent get { self[.ratioNitrogen] }
    @_transparent nonmutating set { self[.ratioNitrogen] = newValue }
  }
  public var ratioCarbonDioxide: Double {
    @_transparent get { self[.ratioCarbonDioxide] }
    @_transparent nonmutating set { self[.ratioCarbonDioxide] = newValue }
  }
  public var ratioVolatiles: Double {
    @_transparent get { self[.ratioVolatiles] }
    @_transparent nonmutating set { self[.ratioVolatiles] = newValue }
  }
  public var ratioPollutant: Double {
    @_transparent get { self[.ratioPollutant] }
    @_transparent nonmutating set { self[.ratioPollutant] = newValue }
  }
  public var ratioWater: Double {
    @_transparent get { self[.ratioWater] }
    @_transparent nonmutating set { self[.ratioWater] = newValue }
  }
  public var horizontal: Double {
    @_transparent get { self[.horizontal] }
    @_transparent nonmutating set { self[.horizontal] = newValue }
  }
  public var vertical: Double {
    @_transparent get { self[.vertical] }
    @_transparent nonmutating set { self[.vertical] = newValue }
  }
  public var horizontalRatio: Double {
    @_transparent get { self[.horizontalRatio] }
    @_transparent nonmutating set { self[.horizontalRatio] = newValue }
  }
  public var verticalRatio: Double {
    @_transparent get { self[.verticalRatio] }
    @_transparent nonmutating set { self[.verticalRatio] = newValue }
  }
  public var solarAngle: Double {
    @_transparent get { self[.solarAngle] }
    @_transparent nonmutating set { self[.solarAngle] = newValue }
  }
  public var positionX: Double {
    @_transparent get { self[.positionX] }
    @_transparent nonmutating set { self[.positionX] = newValue }
  }
  public var positionY: Double {
    @_transparent get { self[.positionY] }
    @_transparent nonmutating set { self[.positionY] = newValue }
  }
  public var positionZ: Double {
    @_transparent get { self[.positionZ] }
    @_transparent nonmutating set { self[.positionZ] = newValue }
  }
  public var velocityMagnitude: Double {
    @_transparent get { self[.velocityMagnitude] }
    @_transparent nonmutating set { self[.velocityMagnitude] = newValue }
  }
  public var prefabHash: Double {
    @_transparent get { self[.prefabHash] }
    @_transparent nonmutating set { self[.prefabHash] = newValue }
  }
  public var nameHash: Double {
    @_transparent get { self[.nameHash] }
    @_transparent nonmutating set { self[.nameHash] = newValue }
  }
  public var referenceId: Double {
    @_transparent get { self[.referenceId] }
    @_transparent nonmutating set { self[.referenceId] = newValue }
  }
  public var recipeHash: Double {
    @_transparent get { self[.recipeHash] }
    @_transparent nonmutating set { self[.recipeHash] = newValue }
  }
  public var requestHash: Double {
    @_transparent get { self[.requestHash] }
    @_transparent nonmutating set { self[.requestHash] = newValue }
  }
  public var completionRatio: Double {
    @_transparent get { self[.completionRatio] }
    @_transparent nonmutating set { self[.completionRatio] = newValue }
  }
  public var importCount: Double {
    @_transparent get { self[.importCount] }
    @_transparent nonmutating set { self[.importCount] = newValue }
  }
  public var exportCount: Double {
    @_transparent get { self[.exportCount] }
    @_transparent nonmutating set { self[.exportCount] = newValue }
  }
  public var reagents: Double {
    @_transparent get { self[.reagents] }
    @_transparent nonmutating set { self[.reagents] = newValue }
  }
  public var clearMemory: Double {
    @_transparent get { self[.clearMemory] }
    @_transparent nonmutating set { self[.clearMemory] = newValue }
  }
  public var harvest: Double {
    @_transparent get { self[.harvest] }
    @_transparent nonmutating set { self[.harvest] = newValue }
  }
  public var plant: Double {
    @_transparent get { self[.plant] }
    @_transparent nonmutating set { self[.plant] = newValue }
  }
  public var output: Double {
    @_transparent get { self[.output] }
    @_transparent nonmutating set { self[.output] = newValue }
  }
  public var filtration: Double {
    @_transparent get { self[.filtration] }
    @_transparent nonmutating set { self[.filtration] = newValue }
  }
  public var airRelease: Double {
    @_transparent get { self[.airRelease] }
    @_transparent nonmutating set { self[.airRelease] = newValue }
  }
  public var color: Double {
    @_transparent get { self[.color] }
    @_transparent nonmutating set { self[.color] = newValue }
  }
  public var elevatorLevel: Double {
    @_transparent get { self[.elevatorLevel] }
    @_transparent nonmutating set { self[.elevatorLevel] = newValue }
  }
  public var elevatorSpeed: Double {
    @_transparent get { self[.elevatorSpeed] }
    @_transparent nonmutating set { self[.elevatorSpeed] = newValue }
  }
}

extension SlotType {
  public static var occupied: SlotType { @_transparent get { "Occupied" } }
  public static var open: SlotType { @_transparent get { "Open" } }
  public static var on: SlotType { @_transparent get { "On" } }
  public static var lock: SlotType { @_transparent get { "Lock" } }
  public static var mature: SlotType { @_transparent get { "Mature" } }
  public static var seeding: SlotType { @_transparent get { "Seeding" } }
  public static var occupantHash: SlotType { @_transparent get { "OccupantHash" } }
  public static var quantity: SlotType { @_transparent get { "Quantity" } }
  public static var maxQuantity: SlotType { @_transparent get { "MaxQuantity" } }
  public static var damage: SlotType { @_transparent get { "Damage" } }
  public static var efficiency: SlotType { @_transparent get { "Efficiency" } }
  public static var health: SlotType { @_transparent get { "Health" } }
  public static var growth: SlotType { @_transparent get { "Growth" } }
  public static var filterType: SlotType { @_transparent get { "FilterType" } }
  public static var pressure: SlotType { @_transparent get { "Pressure" } }
  public static var temperature: SlotType { @_transparent get { "Temperature" } }
  public static var charge: SlotType { @_transparent get { "Charge" } }
  public static var chargeRatio: SlotType { @_transparent get { "ChargeRatio" } }
  public static var `class`: SlotType { @_transparent get { "Class" } }
  public static var sortingClass: SlotType { @_transparent get { "SortingClass" } }
  public static var pressureWaste: SlotType { @_transparent get { "PressureWaste" } }
  public static var pressureAir: SlotType { @_transparent get { "PressureAir" } }
  public static var prefabHash: SlotType { @_transparent get { "PrefabHash" } }
  public static var referenceId: SlotType { @_transparent get { "ReferenceId" } }
  public static var volume: SlotType { @_transparent get { "Volume" } }
}

extension SlotValues {
  public var occupied: Bool {
    @_transparent get { self[.occupied] != 0 }
    @_transparent nonmutating set { self[.occupied] = newValue ? 1 : 0 }
  }
  public var open: Bool {
    @_transparent get { self[.open] != 0 }
    @_transparent nonmutating set { self[.open] = newValue ? 1 : 0 }
  }
  public var on: Bool {
    @_transparent get { self[.on] != 0 }
    @_transparent nonmutating set { self[.on] = newValue ? 1 : 0 }
  }
  public var lock: Bool {
    @_transparent get { self[.lock] != 0 }
    @_transparent nonmutating set { self[.lock] = newValue ? 1 : 0 }
  }
  public var mature: Double {
    @_transparent get { self[.mature] }
    @_transparent nonmutating set { self[.mature] = newValue }
  }
  public var seeding: Double {
    @_transparent get { self[.seeding] }
    @_transparent nonmutating set { self[.seeding] = newValue }
  }
  public var occupantHash: Double {
    @_transparent get { self[.occupantHash] }
    @_transparent nonmutating set { self[.occupantHash] = newValue }
  }
  public var quantity: Double {
    @_transparent get { self[.quantity] }
    @_transparent nonmutating set { self[.quantity] = newValue }
  }
  public var maxQuantity: Double {
    @_transparent get { self[.maxQuantity] }
    @_transparent nonmutating set { self[.maxQuantity] = newValue }
  }
  public var damage: Double {
    @_transparent get { self[.damage] }
    @_transparent nonmutating set { self[.damage] = newValue }
  }
  public var efficiency: Double {
    @_transparent get { self[.efficiency] }
    @_transparent nonmutating set { self[.efficiency] = newValue }
  }
  public var health: Double {
    @_transparent get { self[.health] }
    @_transparent nonmutating set { self[.health] = newValue }
  }
  public var growth: Double {
    @_transparent get { self[.growth] }
    @_transparent nonmutating set { self[.growth] = newValue }
  }
  public var filterType: Double {
    @_transparent get { self[.filterType] }
    @_transparent nonmutating set { self[.filterType] = newValue }
  }
  public var pressure: Double {
    @_transparent get { self[.pressure] }
    @_transparent nonmutating set { self[.pressure] = newValue }
  }
  public var temperature: Double {
    @_transparent get { self[.temperature] }
    @_transparent nonmutating set { self[.temperature] = newValue }
  }
  public var charge: Double {
    @_transparent get { self[.charge] }
    @_transparent nonmutating set { self[.charge] = newValue }
  }
  public var chargeRatio: Double {
    @_transparent get { self[.chargeRatio] }
    @_transparent nonmutating set { self[.chargeRatio] = newValue }
  }
  public var `class`: Double {
    @_transparent get { self[.`class`] }
    @_transparent nonmutating set { self[.`class`] = newValue }
  }
  public var sortingClass: Double {
    @_transparent get { self[.sortingClass] }
    @_transparent nonmutating set { self[.sortingClass] = newValue }
  }
  public var pressureWaste: Double {
    @_transparent get { self[.pressureWaste] }
    @_transparent nonmutating set { self[.pressureWaste] = newValue }
  }
  public var pressureAir: Double {
    @_transparent get { self[.pressureAir] }
    @_transparent nonmutating set { self[.pressureAir] = newValue }
  }
  public var prefabHash: Double {
    @_transparent get { self[.prefabHash] }
    @_transparent nonmutating set { self[.prefabHash] = newValue }
  }
  public var referenceId: Double {
    @_transparent get { self[.referenceId] }
    @_transparent nonmutating set { self[.referenceId] = newValue }
  }
  public var volume: Double {
    @_transparent get { self[.volume] }
    @_transparent nonmutating set { self[.volume] = newValue }
  }
}
