/* Every function of ic10_functions.h once. The scenario of macros.c checks
 * it. */
#include "ic10.h"
#include "ic10_functions.h"

int main(void) {
  __ic10_yield();
  __ic10_store(IC10_DB, "Setting", __ic10_load(0, "Temperature") + 1);
  __ic10_store_slot(0, 2, "Quantity", __ic10_load_slot(0, 1, "Quantity"));
  __ic10_store(0, "HasPort", __ic10_is_connected(0) - __ic10_is_connected(5));
  __ic10_store_id(__ic10_load(1, "ReferenceId"), "On", 1);
  __ic10_store(1, "Copy",
               __ic10_load_id(__ic10_load(0, "ReferenceId"), "Temperature"));
  __ic10_sleep(1.2);
  double battery = __ic10_hash("StructureBattery");
  double none = __ic10_hash("StructureNone");
  double name = __ic10_hash("Main one");
  __ic10_store_batch(battery, "Mode", 3);
  __ic10_store_batch_named(battery, name, "Lock", 1);
  __ic10_store(IC10_DB, "Average",
               __ic10_load_batch(battery, "Charge", "Average"));
  __ic10_store(IC10_DB, "Sum", __ic10_load_batch(battery, "Charge", "Sum"));
  __ic10_store(IC10_DB, "Minimum",
               __ic10_load_batch(battery, "Charge", "Minimum"));
  __ic10_store(IC10_DB, "Maximum",
               __ic10_load_batch(battery, "Charge", "Maximum"));
  __ic10_store(IC10_DB, "Count", __ic10_load_batch(battery, "Charge", "Count"));
  __ic10_store(IC10_DB, "Named",
               __ic10_load_batch_named(battery, name, "Charge", "Sum"));
  __ic10_store(IC10_DB, "Slots",
               __ic10_load_batch_slot(battery, 0, "Charge", "Sum"));
  __ic10_store(IC10_DB, "NoAverage",
               __ic10_load_batch(none, "Charge", "Average"));
  __ic10_store(IC10_DB, "NoMaximum",
               __ic10_load_batch(none, "Charge", "Maximum"));
  __ic10_store_batch(battery, "On", 1);
  __ic10_store(
      IC10_DB, "Hashed",
      __ic10_load_batch(__ic10_load(2, "PrefabHash"), "Charge", "Sum"));
  __ic10_store(IC10_DB, "Hash", name);
  __ic10_store(IC10_DB, "Random", __ic10_random());
}
