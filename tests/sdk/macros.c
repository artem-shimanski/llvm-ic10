/* Every macro of ic10.h once. macros.ic10 is the same by hand, so that the SDK
 * can be tested without the compiler. */
#include "ic10.h"

int main(void) {
  yield();
  store(db, Setting, load(d0, Temperature) + 1);
  store_slot(d0, 2, Quantity, load_slot(d0, 1, Quantity));
  store(d0, HasPort, is_connected(d0) - is_connected(d5));
  store_id(load(d1, ReferenceId), On, 1);
  store(d1, Copy, load_id(load(d0, ReferenceId), Temperature));
  sleep(1.2);
  store_batch("StructureBattery", Mode, 3);
  store_batch_named("StructureBattery", "Main one", Lock, 1);
  store(db, Average, load_batch("StructureBattery", Charge, Average));
  store(db, Sum, load_batch("StructureBattery", Charge, Sum));
  store(db, Minimum, load_batch("StructureBattery", Charge, Minimum));
  store(db, Maximum, load_batch("StructureBattery", Charge, Maximum));
  store(db, Count, load_batch("StructureBattery", Charge, Count));
  store(db, Named,
        load_batch_named("StructureBattery", "Main one", Charge, Sum));
  store(db, Slots, load_batch_slot("StructureBattery", 0, Charge, Sum));
  store(db, NoAverage, load_batch("StructureNone", Charge, Average));
  store(db, NoMaximum, load_batch("StructureNone", Charge, Maximum));
  store_batch_hash(hash("StructureBattery"), On, 1);
  store(db, Hashed, load_batch_hash(load(d2, PrefabHash), Charge, Sum));
  store(db, Hash, hash("Main one"));
  store(db, Random, random());
}
