// Tests: Quake III Arena's items by role (games/shooters_edge/games/q3/defs/q3_item_roles.hpp).
// Every class the tables name is a row of the game's item table; every weapon a map lays down is
// read, and so is every ammunition box, health and armour; every role but the two the game has
// nothing for takes one of its items; and the swaps the table is for come out as written.
//
// ge:summary Test: Quake III Arena's item roles name real items and cover the game's set
// ge:keywords test q3 q3-item-roles item-roles remix reads spawns swap_item coverage
// ge:skill classic testing
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/item_roles.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_item_roles.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace {

using namespace ge::classic;  // NOLINT(google-build-using-namespace)

constexpr ItemReading kOtherReads[] = {
    {"weapon_two_barrels", 0, ItemRole::scatter_heavy},
    {"weapon_one_barrel", 0, ItemRole::scatter},
    {"item_boots", 0, ItemRole::quiet},
    {"item_pack", 0, ItemRole::ammo_pack},
    {"item_jacket", 0, ItemRole::armour_light},
};
constexpr ItemSpawn kOtherSpawns[] = {
    {ItemRole::scatter_heavy, "weapon_two_barrels", 0},
    {ItemRole::rapid_heavy, "weapon_chain", 0},
    {ItemRole::health_small, "item_stim", 0},
    {ItemRole::ammo_rapid, "ammo_belt", 0},
};
constexpr GameItems kOther{"other", kOtherReads, kOtherSpawns};

TEST(every_class_the_tables_name_is_a_row_of_the_item_table) {
  for (const ItemReading& r : kQ3Reads)
    CHECK_MSG(q3_find_item(r.class_name, true) > 0, "read: no item " + std::string(r.class_name));
  for (const ItemSpawn& s : kQ3Spawns)
    CHECK_MSG(q3_find_item(s.class_name) > 0, "spawn: no item " + std::string(s.class_name));
  CHECK(kQ3GameItems.game == "q3");
}

TEST(every_weapon_ammunition_health_and_armour_a_map_lays_down_is_read) {
  for (const Q3Item& item : q3_items(true)) {
    const bool wanted =
        (item.kind == kQ3ItemWeapon && item.tag != kQ3Gauntlet && item.tag != kQ3GrapplingHook) ||
        item.kind == kQ3ItemAmmo || item.kind == kQ3ItemHealth || item.kind == kQ3ItemArmor;
    if (!wanted) continue;
    CHECK_MSG(read_item(kQ3GameItems, item.class_name, 0) != nullptr,
              "not read: " + std::string(item.class_name));
  }
  // What no other game has a place for is not read: it stays where it lies or is dropped.
  for (const char* none : {"item_haste", "item_regen", "item_flight", "holdable_teleporter",
                           "holdable_medkit", "weapon_gauntlet", "team_CTF_redflag",
                           "holdable_kamikaze", "item_scout", "item_doubler", "item_redcube"})
    CHECK_MSG(read_item(kQ3GameItems, none, 0) == nullptr, std::string("read: ") + none);
}

TEST(every_role_but_the_pack_and_the_quiet_takes_an_item) {
  for (int role = 0; role <= static_cast<int>(ItemRole::quiet); ++role) {
    const auto r = static_cast<ItemRole>(role);
    const bool none = r == ItemRole::ammo_pack || r == ItemRole::quiet;
    CHECK_MSG((spawn_of(kQ3GameItems, r) == nullptr) == none, "role " + std::to_string(role));
  }
}

TEST(another_games_map_is_dressed_in_these_items_and_back) {
  CHECK(swap_item(kOther, kQ3GameItems, "weapon_two_barrels", 0).becomes == "weapon_shotgun");
  CHECK(swap_item(kOther, kQ3GameItems, "weapon_one_barrel", 0).becomes == "weapon_shotgun");
  CHECK(swap_item(kOther, kQ3GameItems, "item_jacket", 0).becomes == "item_armor_combat");
  const ItemSwap boots = swap_item(kOther, kQ3GameItems, "item_boots", 0);
  CHECK(boots.known && boots.becomes.empty());  // nothing here plays the part
  CHECK(swap_item(kQ3GameItems, kOther, "weapon_shotgun", 0).becomes == "weapon_two_barrels");
  CHECK(swap_item(kQ3GameItems, kOther, "weapon_lightning", 0).becomes == "weapon_chain");
  CHECK(swap_item(kQ3GameItems, kOther, "ammo_lightning", 0).becomes == "ammo_belt");
  CHECK(swap_item(kQ3GameItems, kOther, "item_health", 0).becomes == "item_stim");
  CHECK(!swap_item(kQ3GameItems, kOther, "item_haste", 0).known);
  // Team Arena's weapons on its own maps dressed as another game's.
  CHECK(swap_item(kQ3GameItems, kOther, "weapon_chaingun", 0).becomes == "weapon_chain");
  CHECK(swap_item(kQ3GameItems, kOther, "ammo_belt", 0).becomes == "ammo_belt");
}

}  // namespace
