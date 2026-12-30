// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Names of logic types and properties for them. For a name that is not here use
// a string: d0["Temperature"].
//
// Properties that are switches are Bool. Their number is d0[.on].
//
// No device has all of these values, and the same name can mean different things
// on different devices. The comments give the usual meaning; the Stationpedia in
// the game tells what a device has and what can be written.

/// Names of values of devices, for ``LogicValues/subscript(_:)`` and ``Devices``.
extension LogicType {
  /// Whether the device is switched on.
  public static var on: LogicType { @_transparent get { "On" } }
  /// Whether a door, a valve or a lid is open.
  public static var open: LogicType { @_transparent get { "Open" } }
  /// Whether people are kept from changing the device by hand.
  public static var lock: LogicType { @_transparent get { "Lock" } }
  /// Whether the device reports an error. Usually only to read.
  public static var error: LogicType { @_transparent get { "Error" } }
  /// Whether the device gets power. Only to read.
  public static var power: LogicType { @_transparent get { "Power" } }
  /// Whether the device is running, or starts it.
  public static var activate: LogicType { @_transparent get { "Activate" } }
  /// The mode of the device. What the numbers mean depends on the device.
  public static var mode: LogicType { @_transparent get { "Mode" } }
  /// The main value of the device: the target of a pump or a regulator, the
  /// number on a display, the position of a dial.
  public static var setting: LogicType { @_transparent get { "Setting" } }
  /// Whether the device has nothing to do. Only to read.
  public static var idle: LogicType { @_transparent get { "Idle" } }
  /// The power that is really used, in watts.
  public static var powerActual: LogicType { @_transparent get { "PowerActual" } }
  /// The power that is available, in watts.
  public static var powerPotential: LogicType { @_transparent get { "PowerPotential" } }
  /// The power that is asked for, in watts.
  public static var powerRequired: LogicType { @_transparent get { "PowerRequired" } }
  /// The power that the device itself needs, in watts.
  public static var requiredPower: LogicType { @_transparent get { "RequiredPower" } }
  /// The power that a generator gives, in watts.
  public static var powerGeneration: LogicType { @_transparent get { "PowerGeneration" } }
  /// The charge of a battery, in joules, or what a solar panel gives now, in
  /// watts.
  public static var charge: LogicType { @_transparent get { "Charge" } }
  /// How full something is, from 0 to 1. What that is depends on the device.
  public static var ratio: LogicType { @_transparent get { "Ratio" } }
  /// The amount of what the device holds.
  public static var quantity: LogicType { @_transparent get { "Quantity" } }
  /// The largest value of ``setting``, or the capacity of the device.
  public static var maximum: LogicType { @_transparent get { "Maximum" } }
  /// Temperature in kelvin. 0 °C is 273.15.
  public static var temperature: LogicType { @_transparent get { "Temperature" } }
  /// Pressure in kilopascals.
  public static var pressure: LogicType { @_transparent get { "Pressure" } }
  /// The pressure that the device is set to keep, in kilopascals.
  public static var pressureSetting: LogicType { @_transparent get { "PressureSetting" } }
  /// The limit for the pressure on the inner side, such as the pipe of a vent, in
  /// kilopascals.
  public static var pressureInternal: LogicType { @_transparent get { "PressureInternal" } }
  /// The limit for the pressure on the outer side, such as the room of a vent, in
  /// kilopascals.
  public static var pressureExternal: LogicType { @_transparent get { "PressureExternal" } }
  /// The temperature that the device is set to keep, in kelvin.
  public static var temperatureSetting: LogicType { @_transparent get { "TemperatureSetting" } }
  /// The temperature outside of the device, in kelvin.
  public static var temperatureExternal: LogicType { @_transparent get { "TemperatureExternal" } }
  /// The amount of gas and liquid, in moles.
  public static var totalMoles: LogicType { @_transparent get { "TotalMoles" } }
  /// Volume in litres.
  public static var volume: LogicType { @_transparent get { "Volume" } }
  /// The share of oxygen in the gas, from 0 to 1.
  public static var ratioOxygen: LogicType { @_transparent get { "RatioOxygen" } }
  /// The share of nitrogen in the gas, from 0 to 1.
  public static var ratioNitrogen: LogicType { @_transparent get { "RatioNitrogen" } }
  /// The share of carbon dioxide in the gas, from 0 to 1.
  public static var ratioCarbonDioxide: LogicType { @_transparent get { "RatioCarbonDioxide" } }
  /// The share of volatiles in the gas, from 0 to 1.
  public static var ratioVolatiles: LogicType { @_transparent get { "RatioVolatiles" } }
  /// The share of pollutant in the gas, from 0 to 1.
  public static var ratioPollutant: LogicType { @_transparent get { "RatioPollutant" } }
  /// The share of water in the gas, from 0 to 1.
  public static var ratioWater: LogicType { @_transparent get { "RatioWater" } }
  /// The horizontal angle, in degrees.
  public static var horizontal: LogicType { @_transparent get { "Horizontal" } }
  /// The vertical angle, in degrees.
  public static var vertical: LogicType { @_transparent get { "Vertical" } }
  /// The horizontal position as a part of its range, from 0 to 1.
  public static var horizontalRatio: LogicType { @_transparent get { "HorizontalRatio" } }
  /// The vertical position as a part of its range, from 0 to 1.
  public static var verticalRatio: LogicType { @_transparent get { "VerticalRatio" } }
  /// The angle between a daylight sensor and the sun, in degrees.
  public static var solarAngle: LogicType { @_transparent get { "SolarAngle" } }
  /// The place in the world along the X axis.
  public static var positionX: LogicType { @_transparent get { "PositionX" } }
  /// The place in the world along the Y axis, which is the height.
  public static var positionY: LogicType { @_transparent get { "PositionY" } }
  /// The place in the world along the Z axis.
  public static var positionZ: LogicType { @_transparent get { "PositionZ" } }
  /// Speed, without its direction.
  public static var velocityMagnitude: LogicType { @_transparent get { "VelocityMagnitude" } }
  /// The hash of the kind of the device, for ``Devices/init(prefabHash:)``. Only
  /// to read.
  public static var prefabHash: LogicType { @_transparent get { "PrefabHash" } }
  /// The hash of the label of the device. Only to read.
  public static var nameHash: LogicType { @_transparent get { "NameHash" } }
  /// The number of this one device, for ``RemoteDevice``. Only to read.
  public static var referenceId: LogicType { @_transparent get { "ReferenceId" } }
  /// The hash of what the device makes or is set to make.
  public static var recipeHash: LogicType { @_transparent get { "RecipeHash" } }
  /// Write the hash of an item to ask a storage device for it.
  public static var requestHash: LogicType { @_transparent get { "RequestHash" } }
  /// How much of the present job is done, from 0 to 1.
  public static var completionRatio: LogicType { @_transparent get { "CompletionRatio" } }
  /// How many items went in since the last ``clearMemory``.
  public static var importCount: LogicType { @_transparent get { "ImportCount" } }
  /// How many items came out since the last ``clearMemory``.
  public static var exportCount: LogicType { @_transparent get { "ExportCount" } }
  /// The total amount of reagents in the device.
  public static var reagents: LogicType { @_transparent get { "Reagents" } }
  /// Write 1 to set the counters of items to 0.
  public static var clearMemory: LogicType { @_transparent get { "ClearMemory" } }
  /// Write 1 to harvest.
  public static var harvest: LogicType { @_transparent get { "Harvest" } }
  /// Write 1 to plant.
  public static var plant: LogicType { @_transparent get { "Plant" } }
  /// Where a sorter or a similar device sends the next item.
  public static var output: LogicType { @_transparent get { "Output" } }
  /// The filtration of a suit or a similar device.
  public static var filtration: LogicType { @_transparent get { "Filtration" } }
  /// The air release of a suit or a similar device.
  public static var airRelease: LogicType { @_transparent get { "AirRelease" } }
  /// The number of the colour of a lamp or a display.
  public static var color: LogicType { @_transparent get { "Color" } }
  /// The level that the elevator is at or is sent to.
  public static var elevatorLevel: LogicType { @_transparent get { "ElevatorLevel" } }
  /// The speed of the elevator.
  public static var elevatorSpeed: LogicType { @_transparent get { "ElevatorSpeed" } }
}

/// Values of devices as properties. A switch is a `Bool`: 0 is false, anything else
/// is true.
extension LogicValues {
  /// Whether the device is switched on.
  public var on: Bool {
    @_transparent get { self[.on] != 0 }
    @_transparent nonmutating set { self[.on] = newValue ? 1 : 0 }
  }
  /// Whether a door, a valve or a lid is open.
  public var open: Bool {
    @_transparent get { self[.open] != 0 }
    @_transparent nonmutating set { self[.open] = newValue ? 1 : 0 }
  }
  /// Whether people are kept from changing the device by hand.
  public var lock: Bool {
    @_transparent get { self[.lock] != 0 }
    @_transparent nonmutating set { self[.lock] = newValue ? 1 : 0 }
  }
  /// Whether the device reports an error. Usually only to read.
  public var error: Bool {
    @_transparent get { self[.error] != 0 }
    @_transparent nonmutating set { self[.error] = newValue ? 1 : 0 }
  }
  /// Whether the device gets power. Only to read.
  public var power: Bool {
    @_transparent get { self[.power] != 0 }
    @_transparent nonmutating set { self[.power] = newValue ? 1 : 0 }
  }
  /// Whether the device is running, or starts it.
  public var activate: Bool {
    @_transparent get { self[.activate] != 0 }
    @_transparent nonmutating set { self[.activate] = newValue ? 1 : 0 }
  }
  /// The mode of the device. What the numbers mean depends on the device.
  public var mode: Double {
    @_transparent get { self[.mode] }
    @_transparent nonmutating set { self[.mode] = newValue }
  }
  /// The main value of the device: the target of a pump or a regulator, the
  /// number on a display, the position of a dial.
  public var setting: Double {
    @_transparent get { self[.setting] }
    @_transparent nonmutating set { self[.setting] = newValue }
  }
  /// Whether the device has nothing to do. Only to read.
  public var idle: Bool {
    @_transparent get { self[.idle] != 0 }
    @_transparent nonmutating set { self[.idle] = newValue ? 1 : 0 }
  }
  /// The power that is really used, in watts.
  public var powerActual: Double {
    @_transparent get { self[.powerActual] }
    @_transparent nonmutating set { self[.powerActual] = newValue }
  }
  /// The power that is available, in watts.
  public var powerPotential: Double {
    @_transparent get { self[.powerPotential] }
    @_transparent nonmutating set { self[.powerPotential] = newValue }
  }
  /// The power that is asked for, in watts.
  public var powerRequired: Double {
    @_transparent get { self[.powerRequired] }
    @_transparent nonmutating set { self[.powerRequired] = newValue }
  }
  /// The power that the device itself needs, in watts.
  public var requiredPower: Double {
    @_transparent get { self[.requiredPower] }
    @_transparent nonmutating set { self[.requiredPower] = newValue }
  }
  /// The power that a generator gives, in watts.
  public var powerGeneration: Double {
    @_transparent get { self[.powerGeneration] }
    @_transparent nonmutating set { self[.powerGeneration] = newValue }
  }
  /// The charge of a battery, in joules, or what a solar panel gives now, in
  /// watts.
  public var charge: Double {
    @_transparent get { self[.charge] }
    @_transparent nonmutating set { self[.charge] = newValue }
  }
  /// How full something is, from 0 to 1. What that is depends on the device.
  public var ratio: Double {
    @_transparent get { self[.ratio] }
    @_transparent nonmutating set { self[.ratio] = newValue }
  }
  /// The amount of what the device holds.
  public var quantity: Double {
    @_transparent get { self[.quantity] }
    @_transparent nonmutating set { self[.quantity] = newValue }
  }
  /// The largest value of ``setting``, or the capacity of the device.
  public var maximum: Double {
    @_transparent get { self[.maximum] }
    @_transparent nonmutating set { self[.maximum] = newValue }
  }
  /// Temperature in kelvin. 0 °C is 273.15.
  public var temperature: Double {
    @_transparent get { self[.temperature] }
    @_transparent nonmutating set { self[.temperature] = newValue }
  }
  /// Pressure in kilopascals.
  public var pressure: Double {
    @_transparent get { self[.pressure] }
    @_transparent nonmutating set { self[.pressure] = newValue }
  }
  /// The pressure that the device is set to keep, in kilopascals.
  public var pressureSetting: Double {
    @_transparent get { self[.pressureSetting] }
    @_transparent nonmutating set { self[.pressureSetting] = newValue }
  }
  /// The limit for the pressure on the inner side, such as the pipe of a vent, in
  /// kilopascals.
  public var pressureInternal: Double {
    @_transparent get { self[.pressureInternal] }
    @_transparent nonmutating set { self[.pressureInternal] = newValue }
  }
  /// The limit for the pressure on the outer side, such as the room of a vent, in
  /// kilopascals.
  public var pressureExternal: Double {
    @_transparent get { self[.pressureExternal] }
    @_transparent nonmutating set { self[.pressureExternal] = newValue }
  }
  /// The temperature that the device is set to keep, in kelvin.
  public var temperatureSetting: Double {
    @_transparent get { self[.temperatureSetting] }
    @_transparent nonmutating set { self[.temperatureSetting] = newValue }
  }
  /// The temperature outside of the device, in kelvin.
  public var temperatureExternal: Double {
    @_transparent get { self[.temperatureExternal] }
    @_transparent nonmutating set { self[.temperatureExternal] = newValue }
  }
  /// The amount of gas and liquid, in moles.
  public var totalMoles: Double {
    @_transparent get { self[.totalMoles] }
    @_transparent nonmutating set { self[.totalMoles] = newValue }
  }
  /// Volume in litres.
  public var volume: Double {
    @_transparent get { self[.volume] }
    @_transparent nonmutating set { self[.volume] = newValue }
  }
  /// The share of oxygen in the gas, from 0 to 1.
  public var ratioOxygen: Double {
    @_transparent get { self[.ratioOxygen] }
    @_transparent nonmutating set { self[.ratioOxygen] = newValue }
  }
  /// The share of nitrogen in the gas, from 0 to 1.
  public var ratioNitrogen: Double {
    @_transparent get { self[.ratioNitrogen] }
    @_transparent nonmutating set { self[.ratioNitrogen] = newValue }
  }
  /// The share of carbon dioxide in the gas, from 0 to 1.
  public var ratioCarbonDioxide: Double {
    @_transparent get { self[.ratioCarbonDioxide] }
    @_transparent nonmutating set { self[.ratioCarbonDioxide] = newValue }
  }
  /// The share of volatiles in the gas, from 0 to 1.
  public var ratioVolatiles: Double {
    @_transparent get { self[.ratioVolatiles] }
    @_transparent nonmutating set { self[.ratioVolatiles] = newValue }
  }
  /// The share of pollutant in the gas, from 0 to 1.
  public var ratioPollutant: Double {
    @_transparent get { self[.ratioPollutant] }
    @_transparent nonmutating set { self[.ratioPollutant] = newValue }
  }
  /// The share of water in the gas, from 0 to 1.
  public var ratioWater: Double {
    @_transparent get { self[.ratioWater] }
    @_transparent nonmutating set { self[.ratioWater] = newValue }
  }
  /// The horizontal angle, in degrees.
  public var horizontal: Double {
    @_transparent get { self[.horizontal] }
    @_transparent nonmutating set { self[.horizontal] = newValue }
  }
  /// The vertical angle, in degrees.
  public var vertical: Double {
    @_transparent get { self[.vertical] }
    @_transparent nonmutating set { self[.vertical] = newValue }
  }
  /// The horizontal position as a part of its range, from 0 to 1.
  public var horizontalRatio: Double {
    @_transparent get { self[.horizontalRatio] }
    @_transparent nonmutating set { self[.horizontalRatio] = newValue }
  }
  /// The vertical position as a part of its range, from 0 to 1.
  public var verticalRatio: Double {
    @_transparent get { self[.verticalRatio] }
    @_transparent nonmutating set { self[.verticalRatio] = newValue }
  }
  /// The angle between a daylight sensor and the sun, in degrees.
  public var solarAngle: Double {
    @_transparent get { self[.solarAngle] }
    @_transparent nonmutating set { self[.solarAngle] = newValue }
  }
  /// The place in the world along the X axis.
  public var positionX: Double {
    @_transparent get { self[.positionX] }
    @_transparent nonmutating set { self[.positionX] = newValue }
  }
  /// The place in the world along the Y axis, which is the height.
  public var positionY: Double {
    @_transparent get { self[.positionY] }
    @_transparent nonmutating set { self[.positionY] = newValue }
  }
  /// The place in the world along the Z axis.
  public var positionZ: Double {
    @_transparent get { self[.positionZ] }
    @_transparent nonmutating set { self[.positionZ] = newValue }
  }
  /// Speed, without its direction.
  public var velocityMagnitude: Double {
    @_transparent get { self[.velocityMagnitude] }
    @_transparent nonmutating set { self[.velocityMagnitude] = newValue }
  }
  /// The hash of the kind of the device, for ``Devices/init(prefabHash:)``. Only
  /// to read.
  public var prefabHash: Double {
    @_transparent get { self[.prefabHash] }
    @_transparent nonmutating set { self[.prefabHash] = newValue }
  }
  /// The hash of the label of the device. Only to read.
  public var nameHash: Double {
    @_transparent get { self[.nameHash] }
    @_transparent nonmutating set { self[.nameHash] = newValue }
  }
  /// The number of this one device, for ``RemoteDevice``. Only to read.
  public var referenceId: Double {
    @_transparent get { self[.referenceId] }
    @_transparent nonmutating set { self[.referenceId] = newValue }
  }
  /// The hash of what the device makes or is set to make.
  public var recipeHash: Double {
    @_transparent get { self[.recipeHash] }
    @_transparent nonmutating set { self[.recipeHash] = newValue }
  }
  /// Write the hash of an item to ask a storage device for it.
  public var requestHash: Double {
    @_transparent get { self[.requestHash] }
    @_transparent nonmutating set { self[.requestHash] = newValue }
  }
  /// How much of the present job is done, from 0 to 1.
  public var completionRatio: Double {
    @_transparent get { self[.completionRatio] }
    @_transparent nonmutating set { self[.completionRatio] = newValue }
  }
  /// How many items went in since the last ``clearMemory``.
  public var importCount: Double {
    @_transparent get { self[.importCount] }
    @_transparent nonmutating set { self[.importCount] = newValue }
  }
  /// How many items came out since the last ``clearMemory``.
  public var exportCount: Double {
    @_transparent get { self[.exportCount] }
    @_transparent nonmutating set { self[.exportCount] = newValue }
  }
  /// The total amount of reagents in the device.
  public var reagents: Double {
    @_transparent get { self[.reagents] }
    @_transparent nonmutating set { self[.reagents] = newValue }
  }
  /// Write 1 to set the counters of items to 0.
  public var clearMemory: Double {
    @_transparent get { self[.clearMemory] }
    @_transparent nonmutating set { self[.clearMemory] = newValue }
  }
  /// Write 1 to harvest.
  public var harvest: Double {
    @_transparent get { self[.harvest] }
    @_transparent nonmutating set { self[.harvest] = newValue }
  }
  /// Write 1 to plant.
  public var plant: Double {
    @_transparent get { self[.plant] }
    @_transparent nonmutating set { self[.plant] = newValue }
  }
  /// Where a sorter or a similar device sends the next item.
  public var output: Double {
    @_transparent get { self[.output] }
    @_transparent nonmutating set { self[.output] = newValue }
  }
  /// The filtration of a suit or a similar device.
  public var filtration: Double {
    @_transparent get { self[.filtration] }
    @_transparent nonmutating set { self[.filtration] = newValue }
  }
  /// The air release of a suit or a similar device.
  public var airRelease: Double {
    @_transparent get { self[.airRelease] }
    @_transparent nonmutating set { self[.airRelease] = newValue }
  }
  /// The number of the colour of a lamp or a display.
  public var color: Double {
    @_transparent get { self[.color] }
    @_transparent nonmutating set { self[.color] = newValue }
  }
  /// The level that the elevator is at or is sent to.
  public var elevatorLevel: Double {
    @_transparent get { self[.elevatorLevel] }
    @_transparent nonmutating set { self[.elevatorLevel] = newValue }
  }
  /// The speed of the elevator.
  public var elevatorSpeed: Double {
    @_transparent get { self[.elevatorSpeed] }
    @_transparent nonmutating set { self[.elevatorSpeed] = newValue }
  }
}

/// Names of values of slots.
extension SlotType {
  /// Whether something is in the slot.
  public static var occupied: SlotType { @_transparent get { "Occupied" } }
  /// Whether the thing in the slot is open.
  public static var open: SlotType { @_transparent get { "Open" } }
  /// Whether the thing in the slot is switched on.
  public static var on: SlotType { @_transparent get { "On" } }
  /// Whether the slot is locked.
  public static var lock: SlotType { @_transparent get { "Lock" } }
  /// 1 if the plant is ready for harvest, 0 if it is not, −1 if there is no
  /// plant.
  public static var mature: SlotType { @_transparent get { "Mature" } }
  /// 1 if the plant gives seeds, 0 if it does not, −1 if there is no plant.
  public static var seeding: SlotType { @_transparent get { "Seeding" } }
  /// The hash of the kind of the item, 0 if the slot is empty. Compare it with
  /// ``hash(_:)``.
  public static var occupantHash: SlotType { @_transparent get { "OccupantHash" } }
  /// The number of items in the stack.
  public static var quantity: SlotType { @_transparent get { "Quantity" } }
  /// The largest size of the stack.
  public static var maxQuantity: SlotType { @_transparent get { "MaxQuantity" } }
  /// The damage of the item.
  public static var damage: SlotType { @_transparent get { "Damage" } }
  /// How well the plant grows.
  public static var efficiency: SlotType { @_transparent get { "Efficiency" } }
  /// The health of the plant.
  public static var health: SlotType { @_transparent get { "Health" } }
  /// The stage of growth of the plant.
  public static var growth: SlotType { @_transparent get { "Growth" } }
  /// The gas that the filter takes.
  public static var filterType: SlotType { @_transparent get { "FilterType" } }
  /// The pressure in the canister, in kilopascals.
  public static var pressure: SlotType { @_transparent get { "Pressure" } }
  /// The temperature in the canister, in kelvin.
  public static var temperature: SlotType { @_transparent get { "Temperature" } }
  /// The charge of the battery, in joules.
  public static var charge: SlotType { @_transparent get { "Charge" } }
  /// How full the battery is, from 0 to 1.
  public static var chargeRatio: SlotType { @_transparent get { "ChargeRatio" } }
  /// The number of the class of the item.
  public static var `class`: SlotType { @_transparent get { "Class" } }
  /// The number of the sorting class of the item.
  public static var sortingClass: SlotType { @_transparent get { "SortingClass" } }
  /// The pressure in the waste tank of the suit, in kilopascals.
  public static var pressureWaste: SlotType { @_transparent get { "PressureWaste" } }
  /// The pressure in the air tank of the suit, in kilopascals.
  public static var pressureAir: SlotType { @_transparent get { "PressureAir" } }
  /// The hash of the kind of the item.
  public static var prefabHash: SlotType { @_transparent get { "PrefabHash" } }
  /// The number of this one item.
  public static var referenceId: SlotType { @_transparent get { "ReferenceId" } }
  /// The volume of the canister, in litres.
  public static var volume: SlotType { @_transparent get { "Volume" } }
}

/// Values of slots as properties.
extension SlotValues {
  /// Whether something is in the slot.
  public var occupied: Bool {
    @_transparent get { self[.occupied] != 0 }
    @_transparent nonmutating set { self[.occupied] = newValue ? 1 : 0 }
  }
  /// Whether the thing in the slot is open.
  public var open: Bool {
    @_transparent get { self[.open] != 0 }
    @_transparent nonmutating set { self[.open] = newValue ? 1 : 0 }
  }
  /// Whether the thing in the slot is switched on.
  public var on: Bool {
    @_transparent get { self[.on] != 0 }
    @_transparent nonmutating set { self[.on] = newValue ? 1 : 0 }
  }
  /// Whether the slot is locked.
  public var lock: Bool {
    @_transparent get { self[.lock] != 0 }
    @_transparent nonmutating set { self[.lock] = newValue ? 1 : 0 }
  }
  /// 1 if the plant is ready for harvest, 0 if it is not, −1 if there is no
  /// plant.
  public var mature: Double {
    @_transparent get { self[.mature] }
    @_transparent nonmutating set { self[.mature] = newValue }
  }
  /// 1 if the plant gives seeds, 0 if it does not, −1 if there is no plant.
  public var seeding: Double {
    @_transparent get { self[.seeding] }
    @_transparent nonmutating set { self[.seeding] = newValue }
  }
  /// The hash of the kind of the item, 0 if the slot is empty. Compare it with
  /// ``hash(_:)``.
  public var occupantHash: Double {
    @_transparent get { self[.occupantHash] }
    @_transparent nonmutating set { self[.occupantHash] = newValue }
  }
  /// The number of items in the stack.
  public var quantity: Double {
    @_transparent get { self[.quantity] }
    @_transparent nonmutating set { self[.quantity] = newValue }
  }
  /// The largest size of the stack.
  public var maxQuantity: Double {
    @_transparent get { self[.maxQuantity] }
    @_transparent nonmutating set { self[.maxQuantity] = newValue }
  }
  /// The damage of the item.
  public var damage: Double {
    @_transparent get { self[.damage] }
    @_transparent nonmutating set { self[.damage] = newValue }
  }
  /// How well the plant grows.
  public var efficiency: Double {
    @_transparent get { self[.efficiency] }
    @_transparent nonmutating set { self[.efficiency] = newValue }
  }
  /// The health of the plant.
  public var health: Double {
    @_transparent get { self[.health] }
    @_transparent nonmutating set { self[.health] = newValue }
  }
  /// The stage of growth of the plant.
  public var growth: Double {
    @_transparent get { self[.growth] }
    @_transparent nonmutating set { self[.growth] = newValue }
  }
  /// The gas that the filter takes.
  public var filterType: Double {
    @_transparent get { self[.filterType] }
    @_transparent nonmutating set { self[.filterType] = newValue }
  }
  /// The pressure in the canister, in kilopascals.
  public var pressure: Double {
    @_transparent get { self[.pressure] }
    @_transparent nonmutating set { self[.pressure] = newValue }
  }
  /// The temperature in the canister, in kelvin.
  public var temperature: Double {
    @_transparent get { self[.temperature] }
    @_transparent nonmutating set { self[.temperature] = newValue }
  }
  /// The charge of the battery, in joules.
  public var charge: Double {
    @_transparent get { self[.charge] }
    @_transparent nonmutating set { self[.charge] = newValue }
  }
  /// How full the battery is, from 0 to 1.
  public var chargeRatio: Double {
    @_transparent get { self[.chargeRatio] }
    @_transparent nonmutating set { self[.chargeRatio] = newValue }
  }
  /// The number of the class of the item.
  public var `class`: Double {
    @_transparent get { self[.`class`] }
    @_transparent nonmutating set { self[.`class`] = newValue }
  }
  /// The number of the sorting class of the item.
  public var sortingClass: Double {
    @_transparent get { self[.sortingClass] }
    @_transparent nonmutating set { self[.sortingClass] = newValue }
  }
  /// The pressure in the waste tank of the suit, in kilopascals.
  public var pressureWaste: Double {
    @_transparent get { self[.pressureWaste] }
    @_transparent nonmutating set { self[.pressureWaste] = newValue }
  }
  /// The pressure in the air tank of the suit, in kilopascals.
  public var pressureAir: Double {
    @_transparent get { self[.pressureAir] }
    @_transparent nonmutating set { self[.pressureAir] = newValue }
  }
  /// The hash of the kind of the item.
  public var prefabHash: Double {
    @_transparent get { self[.prefabHash] }
    @_transparent nonmutating set { self[.prefabHash] = newValue }
  }
  /// The number of this one item.
  public var referenceId: Double {
    @_transparent get { self[.referenceId] }
    @_transparent nonmutating set { self[.referenceId] = newValue }
  }
  /// The volume of the canister, in litres.
  public var volume: Double {
    @_transparent get { self[.volume] }
    @_transparent nonmutating set { self[.volume] = newValue }
  }
}
