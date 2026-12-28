import IC10

// Every access of the module once. The scenario of macros.c checks it.

yield()
db.setting = d0.temperature + 1
d0.slot(2).quantity = d0.slot(1).quantity
d0["HasPort"] = (d0.isConnected ? 1 : 0) - (d5.isConnected ? 1 : 0)
RemoteDevice(id: d1.referenceId).on = true
d1["Copy"] = RemoteDevice(id: d0.referenceId).temperature
sleep(1.2)
let batteries = Devices("StructureBattery")
batteries.store(.mode, 3)
batteries.named("Main one").store(.lock, 1)
db["Average"] = batteries.load(.charge, .average)
db["Sum"] = batteries.load(.charge, .sum)
db["Minimum"] = batteries.load(.charge, .minimum)
db["Maximum"] = batteries.load(.charge, .maximum)
db["Count"] = batteries.load(.charge, .count)
db["Named"] = batteries.named("Main one").load(.charge, .sum)
db["Slots"] = batteries.load(slot: 0, .charge, .sum)
db["NoAverage"] = Devices("StructureNone").load(.charge, .average)
db["NoMaximum"] = Devices("StructureNone").load(.charge, .maximum)
batteries.store(.on, 1)
db["Hashed"] = Devices(prefabHash: d2.prefabHash).load(.charge, .sum)
db["Hash"] = hash("Main one")
db["Random"] = random()
