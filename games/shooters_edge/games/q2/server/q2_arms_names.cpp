// Quake II's weapons and items found by the name a player types (`use Railgun`), any case
// (q2_combat.hpp). Apart from the combat so a network client predicting a weapon change links
// the names without the rules.
//
// ge:summary Quake II's weapons and items by typed name, any case
// ge:keywords q2 weapon-name item-name use-command fold-case netclient
// ge:skill shooter
// ge:test tests/shooters_edge_q2_combat_test.cpp
#include "shooters_edge/games/q2/server/q2_combat.hpp"

namespace shooters_edge::server {

namespace {

bool fold_equal(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
    if (low(a[i]) != low(b[i])) return false;
  }
  return true;
}

}  // namespace

int sq_weapon_named(std::string_view name, SqArsenal worn) {
  for (int w = 0; w < kSqWeaponCount; w++)
    if (kSqWeapons[w].arsenal == worn && fold_equal(name, kSqWeapons[w].name)) return w;
  return -1;
}

int sq_item_named(std::string_view name) {
  for (int i = 0; i < kSqItemCount; i++)
    if (fold_equal(name, kSqItems[i].pickup)) return i;
  return -1;
}

}  // namespace shooters_edge::server
