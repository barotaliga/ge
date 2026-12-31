// Quake III Arena's things by their models' names (q3_lent_names.hpp).
//
// ge:summary A model list read for Quake III Arena's items, missiles and weapons
// ge:keywords q3 lent-things q3_lent_table q3_lends q3_lent_weapon remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_lent_test.cpp
#include "shooters_edge/games/q3/client/q3_lent_names.hpp"

#include "shooters_edge/games/q3/defs/q3_arm_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

Q3LentTable::Row row_of(std::string_view name) {
  Q3LentTable::Row row;
  if (name.empty()) return row;
  const std::span<const gc::Q3Item> items = gc::q3_items(true);
  for (size_t n = 1; n < items.size() && row.item == 0; ++n)
    if (items[n].models[0] == name) row.item = int32_t(n);
  if (name == "models/ammo/rocket/rocket.md3") row.shot = gc::kQ3RocketLauncher;
  if (name == "models/ammo/grenade1.md3") row.shot = gc::kQ3GrenadeLauncher;
  if (name == "models/weaphits/bfg.md3") row.shot = gc::kQ3Bfg;
  if (name == gc::kQ3PlasmaGlow) row.shot = gc::kQ3PlasmaGun;
  return row;
}

}  // namespace

Q3LentTable q3_lent_table(std::span<const std::string> names) {
  Q3LentTable t;
  t.rows.reserve(names.size());
  for (const std::string& n : names) {
    t.rows.push_back(row_of(n));
    t.any = t.any || t.rows.back().item != 0 || t.rows.back().shot != 0;
  }
  return t;
}

bool q3_lends(std::span<const std::string> names) { return q3_lent_table(names).any; }

int32_t q3_lent_weapon(std::string_view model) {
  const int32_t row = row_of(model).item;
  if (row == 0) return 0;
  const gc::Q3Item& item = gc::q3_items(true)[size_t(row)];
  return item.kind == gc::kQ3ItemWeapon ? item.tag : 0;
}

}  // namespace shooters_edge::client
