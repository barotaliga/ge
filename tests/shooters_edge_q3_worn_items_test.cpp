// Quake's and Quake II's items in Quake III Arena's places (classic remix's `cr_items`, the
// server's `sv_wear`, M93b): each wear names its items' amounts and looks; armour goes by the worn
// game's own rule and shares a blow by its tier; health and ammunition give the worn game's points
// and rounds; another game's armour never drains; and a place with no row keeps its own item.
//
// ge:summary Tests Quake's and Quake II's armour, health and ammunition in Quake III Arena's rules
// ge:keywords test remix cr_items sv_wear q3 worn-items armour-tier armour-rule health-amount
// ge:keywords ammo-amount q3_pick_up q3_can_grab q3_hurt
// ge:skill shooter testing
#include <cstdint>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/q1/defs/q1_body.hpp"
#include "shooters_edge/games/q2/defs/q2_body.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;

int32_t row(const char* name) { return gc::q3_find_item(name, true); }

gc::Q3PlayerState fresh() {
  gc::Q3PlayerState ps{};
  ps.stats[gc::kQ3StatMaxHealth] = 100;
  ps.stats[gc::kQ3StatHealth] = 100;
  return ps;
}

// Picks `name` up under `worn` when it may be taken; false when it stays lying.
bool take(gc::Q3PlayerState& ps, const char* name, const gc::Q3WornItems* worn) {
  if (!gc::q3_can_grab(gc::kQ3GameFreeForAll, row(name), false, ps, 0, worn)) return false;
  int32_t health = ps.stats[gc::kQ3StatHealth];
  gc::Q3Pickup how;
  how.worn = worn;
  gc::q3_pick_up(ps, health, row(name), how);
  return true;
}

int32_t armour_kept(gc::Q3PlayerState& ps, int32_t damage, const gc::Q3WornItems* worn) {
  gc::Q3Blow blow;
  blow.damage = damage;
  gc::Q3Target target;
  target.worn = worn;
  return gc::q3_hurt(ps, blow, target).armour;
}

}  // namespace

// The wears carry their items; the arena's own server has none.
TEST(each_wear_carries_its_items) {
  CHECK(sv::q3_wear("q1") != nullptr && sv::q3_wear("q1")->items == &gc::kQ3WornQuake);
  CHECK(sv::q3_wear("q2") != nullptr && sv::q3_wear("q2")->items == &gc::kQ3WornQuake2);
  // Every row names a real place of the table.
  for (const gc::Q3WornItems* w : {&gc::kQ3WornQuake, &gc::kQ3WornQuake2})
    for (const gc::Q3WornItem& it : w->items)
      CHECK_MSG(row(std::string(it.class_name).c_str()) > 0, std::string(it.class_name));
  CHECK(gc::q3_worn_item(&gc::kQ3WornQuake, "ammo_bfg") == nullptr);  // the BFG keeps its own
  CHECK(gc::q3_worn_item(nullptr, "item_armor_body") == nullptr);
}

// Quake's armour: the red replaces anything weaker outright, the yellow does not replace a red,
// a shard adds onto the worn armour up to its value; a blow is shared at the tier's rate and the
// armour never drains.
TEST(quakes_armour_goes_by_quakes_rule) {
  const gc::Q3WornItems* q1 = &gc::kQ3WornQuake;
  gc::Q3PlayerState ps = fresh();
  CHECK(take(ps, "item_armor_combat", q1));
  CHECK(ps.stats[gc::kQ3StatArmor] == 150 && ps.stats[gc::kQ3StatArmourTier] == 2);
  CHECK(take(ps, "item_armor_body", q1));
  CHECK(ps.stats[gc::kQ3StatArmor] == 200 && ps.stats[gc::kQ3StatArmourTier] == 3);
  CHECK(!take(ps, "item_armor_combat", q1));  // 0.6 x 150 is less than 0.8 x 200
  CHECK(!take(ps, "item_armor_shard", q1));   // full
  // 0.8 of 50, rounded up.
  CHECK(armour_kept(ps, 50, q1) == 40 && ps.stats[gc::kQ3StatArmor] == 160);
  CHECK(take(ps, "item_armor_shard", q1) && ps.stats[gc::kQ3StatArmor] == 165);
  int32_t health = 100;
  gc::q3_second(ps, health);
  CHECK(ps.stats[gc::kQ3StatArmor] == 165);  // above the most, and still no drain
  // Worn away, the tier goes with it.
  armour_kept(ps, 1000, q1);
  CHECK(ps.stats[gc::kQ3StatArmor] == 0 && ps.stats[gc::kQ3StatArmourTier] == 0);
  CHECK(take(ps, "item_armor_shard", q1));  // a shard alone: green's share
  CHECK(ps.stats[gc::kQ3StatArmor] == 5 && ps.stats[gc::kQ3StatArmourTier] == 1);
}

// Quake II's armour: its own take rule (a better armour carries the worn count over at the worn
// share, a weaker one adds its converted count up to the worn one's most, a shard adds 2).
TEST(quake_twos_armour_goes_by_quake_twos_rule) {
  const gc::Q3WornItems* q2 = &gc::kQ3WornQuake2;
  gc::Q3PlayerState ps = fresh();
  CHECK(take(ps, "item_armor_combat", q2));
  CHECK(ps.stats[gc::kQ3StatArmor] == 50 && ps.stats[gc::kQ3StatArmourTier] == 2);
  CHECK(take(ps, "item_armor_body", q2));
  const gc::Q2Armour want = gc::q2_take_armour(2, 50, 3);
  CHECK(ps.stats[gc::kQ3StatArmor] == want.count && ps.stats[gc::kQ3StatArmourTier] == 3);
  CHECK(take(ps, "item_armor_shard", q2) && ps.stats[gc::kQ3StatArmor] == want.count + 2);
  const int32_t before = ps.stats[gc::kQ3StatArmor];
  CHECK(armour_kept(ps, 10, q2) == 8 && ps.stats[gc::kQ3StatArmor] == before - 8);
}

// Health and ammunition give the worn game's amounts; the small and mega health pass the most only
// where that game's do.
TEST(health_and_ammunition_give_the_worn_games_amounts) {
  gc::Q3PlayerState ps = fresh();
  ps.stats[gc::kQ3StatHealth] = 50;
  CHECK(take(ps, "item_health_large", &gc::kQ3WornQuake) && ps.stats[gc::kQ3StatHealth] == 75);
  CHECK(take(ps, "item_health_small", &gc::kQ3WornQuake) && ps.stats[gc::kQ3StatHealth] == 90);
  ps.stats[gc::kQ3StatHealth] = 100;
  CHECK(!take(ps, "item_health_small", &gc::kQ3WornQuake));  // Quake's small box stops at 100
  CHECK(take(ps, "item_health_small", &gc::kQ3WornQuake2) && ps.stats[gc::kQ3StatHealth] == 102);
  CHECK(take(ps, "item_health_mega", &gc::kQ3WornQuake2) && ps.stats[gc::kQ3StatHealth] == 200);
  CHECK(take(ps, "ammo_bullets", &gc::kQ3WornQuake) && ps.ammo[gc::kQ3Machinegun] == 20);
  CHECK(take(ps, "ammo_slugs", &gc::kQ3WornQuake) && ps.ammo[gc::kQ3Railgun] == 25);
  CHECK(take(ps, "ammo_cells", &gc::kQ3WornQuake2) &&
        ps.ammo[gc::kQ3PlasmaGun] == gc::kQ2AmmoCells);
  CHECK(take(ps, "ammo_bfg", &gc::kQ3WornQuake2) && ps.ammo[gc::kQ3Bfg] == 15);  // its own box
  // Without a wear: the arena's own.
  gc::Q3PlayerState own = fresh();
  CHECK(take(own, "item_armor_body", nullptr) && own.stats[gc::kQ3StatArmor] == 100 &&
        own.stats[gc::kQ3StatArmourTier] == 0);
  CHECK(armour_kept(own, 50, nullptr) == 33);  // 0.66, rounded up
}
