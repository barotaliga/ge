// Tests: the HUD follows the things worn (`cr_items`), each way: Quake III Arena's HUD fed by
// Quake's and Quake II's rules (games/q3/client/q3_worn_bar.hpp), Quake's and Quake II's bars fed
// by a Quake III Arena player (q3_over_status.hpp, q2_worn_bar.hpp), and the thing just picked up
// found as the one gone from within reach (client/held/pickup_watch.hpp).
//
// ge:summary Tests: each game's own HUD over another game's rules, and the item just taken
// ge:keywords test q3 worn-bar q3_worn_step q3_over_step worn_stats watch_pickups cr_items remix
// ge:skill ui shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/held/pickup_watch.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q3/client/q3_over_status.hpp"
#include "shooters_edge/games/q3/client/q3_worn_bar.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
namespace pr = shooters_edge::profiles;
namespace sv = shooters_edge::server;

int32_t item_named(std::string_view class_name) {
  const auto items = gc::q3_items(true);
  for (size_t i = 1; i < items.size(); ++i)
    if (items[i].class_name == class_name) return int32_t(i);
  return 0;
}

const pr::RemixArsenal* quake_wearing_q3() {
  for (const pr::RemixArsenal& a : pr::kRemixArsenals)
    if (a.items == "q3") return &a;
  return nullptr;
}

}  // namespace

TEST(quakes_player_in_quake_iii_arenas_hud) {
  const pr::RemixArsenal* worn = quake_wearing_q3();
  CHECK(worn != nullptr);
  if (worn == nullptr) return;
  hud::Status st;
  st.health = 100;
  st.owned = 1;  // the first gun
  st.weapon = hud::Weapon::shotgun;
  st.ammo = {25, 0, 0, 0};
  st.power_s[size_t(hud::Power::damage)] = 12;
  cl::Q3Worn now = cl::q3_worn_of(st, worn);
  CHECK(now.weapon > 0);
  CHECK(now.ammo[size_t(now.weapon)] == 25);
  CHECK((now.weapon_bits >> now.weapon & 1) != 0);
  CHECK(now.power_s[gc::kQ3PowerQuad] == 12.0);

  cl::Q3WornBar bar;
  cl::q3_worn_step(bar, now, st, "", 10);
  st.picked_model = "models/powerups/health/medium_cross.md3";
  st.picked_at_s = 10.5;
  cl::q3_worn_step(bar, now, st, "", 10.5);
  hud::Q3HudInput in;
  cl::q3_worn_input(bar, st, false, "sarge", in);
  CHECK(in.health == 100);
  CHECK(in.pickup_name == "25 Health");
  CHECK(in.leader == hud::kQ3NoScore);
  // A shot: the rounds go grey until the next is ready.
  --now.ammo[size_t(now.weapon)];
  cl::q3_worn_step(bar, now, st, "", 10.51);
  CHECK(bar.state.weapon_state == int32_t(gc::kQ3WeaponFiring));
  cl::q3_worn_step(bar, now, st, "", 14);
  CHECK(bar.state.weapon_state == int32_t(gc::kQ3WeaponReady));
}

TEST(quake_iii_arenas_player_in_quakes_bar) {
  const sv::Q3Wear* wear = sv::q3_wear("q1");
  CHECK(cl::q3_bar_over(wear));
  CHECK(!cl::q3_bar_over(nullptr));
  gc::Q3PlayerState me{};
  me.client = 0;
  me.stats[gc::kQ3StatHealth] = 100;
  me.weapon = gc::kQ3Machinegun;  // Quake's shotgun
  me.stats[gc::kQ3StatWeapons] = 1 << gc::kQ3Machinegun | 1 << gc::kQ3Shotgun;
  me.ammo[gc::kQ3Machinegun] = 20;
  me.ammo[gc::kQ3Shotgun] = 50;
  hud::Q3HudMemory memory;
  cl::Q3OverMemory kept;
  cl::q3_over_step(kept, *wear, me, memory, 1000, 1);
  CHECK(kept.status.weapon == hud::Weapon::shotgun);
  CHECK(kept.status.has(hud::Weapon::double_shotgun));
  CHECK(kept.status.ammo[size_t(hud::Ammo::shells)] == 20);  // the weapon in hand's
  CHECK(kept.status.armour_class == hud::ArmourClass::none);

  // The red armour taken stays red as it wears down.
  me.stats[gc::kQ3StatArmor] = 200;
  memory.pickup_item = item_named("item_armor_body");
  memory.pickup_since = 1500;
  cl::q3_over_step(kept, *wear, me, memory, 1500, 1.5);
  me.stats[gc::kQ3StatArmor] = 40;
  cl::q3_over_step(kept, *wear, me, memory, 1600, 1.6);
  CHECK(kept.status.armour_class == hud::ArmourClass::heavy);
  CHECK(kept.status.hurt_at == 1.6);

  hud::Q3HudInput in;
  in.pickup_since = 5;
  in.power_until[gc::kQ3PowerQuad] = in.power_until[gc::kQ3PowerHaste] = 9000;
  cl::q3_over_clear(*wear, in);
  CHECK(!in.on.status);
  CHECK(in.pickup_since == 0);
  CHECK(in.power_until[gc::kQ3PowerQuad] == 0);
  CHECK(in.power_until[gc::kQ3PowerHaste] == 9000);  // Quake's bar has no picture of it
}

// Return to Castle Wolfenstein's bar shows no powers, so Quake III Arena's own timers stay up.
TEST(wolfensteins_bar_leaves_the_powers_timers) {
  sv::Q3Wear wear;
  wear.id = "rtcw";
  hud::Q3HudInput in;
  in.power_until[gc::kQ3PowerQuad] = 9000;
  cl::q3_over_clear(wear, in);
  CHECK(!in.on.status);
  CHECK(in.power_until[gc::kQ3PowerQuad] == 9000);
}

TEST(quake_iii_arenas_player_in_quake_iis_bar) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  CHECK(cl::q3_bar_over(wear));
  gc::Q3PlayerState me{};
  me.client = 0;
  me.stats[gc::kQ3StatHealth] = 100;
  me.weapon = gc::kQ3PlasmaGun;  // Quake II's hyperblaster
  me.stats[gc::kQ3StatWeapons] = 1 << gc::kQ3PlasmaGun;
  me.ammo[gc::kQ3PlasmaGun] = 77;
  hud::Q3HudMemory memory;
  cl::Q3OverMemory kept;
  cl::q3_over_step(kept, *wear, me, memory, 1000, 1);
  // The model each number is in the hand: the lender's own file.
  CHECK(kept.status.lent.held[size_t(gc::kQ3PlasmaGun)] == "models/weapons/v_hyperb/tris.md2");
  CHECK(kept.status.lent.held[0].empty());
  memory.pickup_item = item_named("item_health");
  memory.pickup_since = 1500;
  cl::q3_over_step(kept, *wear, me, memory, 1500, 1.5);
  const auto stats = cl::worn_stats(kept.status, true);
  CHECK(cl::worn_image(stats[2]) == "a_cells");
  CHECK(int(stats[3]) == 77);
  CHECK(stats[7] != 0);  // the health taken, by its own name
  CHECK(stats[8] != 0);
  const auto later = [&] {
    cl::q3_over_step(kept, *wear, me, memory, 6000, 6);
    return cl::worn_stats(kept.status, true);
  }();
  CHECK(int(later[7]) == 0);
}

TEST(the_thing_taken_is_the_one_gone) {
  const std::vector<std::string> names = {"", "a.md3", "b.md3"};
  const auto thing = [](int entity, int model, float x) {
    cl::Placed p;
    p.entity = entity, p.modelindex = model, p.origin = {x, 0, 0};
    return p;
  };
  cl::PickupWatch w;
  const std::vector<cl::Placed> both = {thing(5, 1, 40), thing(6, 2, 300)};
  cl::watch_pickups(w, both, names, {}, 1);
  cl::watch_pickups(w, both, names, {10, 0, 0}, 1.01);
  CHECK(w.model.empty());
  const std::vector<cl::Placed> far_one = {thing(6, 2, 300)};
  cl::watch_pickups(w, far_one, names, {20, 0, 0}, 1.02);
  CHECK(w.model == "a.md3");
  CHECK(w.at_s == 1.02);
  // Walked away from, or carried off by a teleporter: nothing was taken.
  cl::PickupWatch z;
  cl::watch_pickups(z, both, names, {}, 1);
  cl::watch_pickups(z, far_one, names, {5000, 0, 0}, 1.01);
  CHECK(z.model.empty());
}
