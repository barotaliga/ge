// Our own weapons, ammunition, armour and health in Quake III Arena's places (`cr_items se` there,
// the server's `sv_wear se`): four slots hold one of ours each and the rest stay the game's own; a
// shot is all our row says (classic/own_arsenal.hpp), at our clock and for our ammunition; boxes,
// armour and health give our amounts, up to our own most; and the server tells whoever joins.
//
// ge:summary Tests our own weapons and items in Quake III Arena's slots and places
// ge:keywords test remix cr_items sv_wear q3 own-arsenal worn-arms by_row worn-items
// ge:keywords q3_worn_shot q3_pick_up both-launchers half-shot
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/profiles/own_remix.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;

sv::MapSpec hall_spec() {
  static const std::shared_ptr<sv::Q3ScenarioHall> hall = [] {
    std::string error;
    std::shared_ptr<sv::Q3ScenarioHall> made = sv::q3_scenario_hall(&error);
    CHECK_MSG(made != nullptr, error);
    return made;
  }();
  sv::MapSpec spec;
  spec.name = "hall";
  spec.entities = std::string(sv::q3_scenario_entities());
  spec.brushes = std::shared_ptr<const ge::bsp::Map>(hall, &hall->map);
  return spec;
}

constexpr int32_t kFull = 10000;

// Anna (0) looks along +x at Bo (1), each put back at his place before every frame, on a server
// that plays with ours.
struct Stage {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sh::Vec3f at[2] = {{-250, -250, 24}, {-50, -250, 24}};

  Stage() : r(sv::q3_runner(sv::make_q3_server({}))) {
    CHECK(r.console("set sv_wear \"se\""));
    std::string error;
    CHECK_MSG(r.start(hall_spec(), error), error);
    r.connect(0, "Anna", false, false);
    r.connect(1, "Bo", false, false);
    tick(0, 0, 8);
    gc::Q3PlayerState& ps = g().clients[0].ps;
    for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
      ps.stats[gc::kQ3StatWeapons] |= 1 << w;
      ps.ammo[w] = w == gc::kQ3Gauntlet ? -1 : 50;
    }
  }
  sv::Q3Game& g() const { return sv::q3_of(r)->game; }
  gc::Q3PlayerState& anna() const { return g().clients[0].ps; }
  void put(int n) {
    sv::Q3Game& game = g();
    sv::Q3Ent& e = game.ents[n];
    gc::Q3PlayerState& ps = game.clients[n].ps;
    sv::q3_unlink(game.space, e);
    gc::q3_put(ps.origin, at[n]);
    ps.velocity[0] = ps.velocity[1] = ps.velocity[2] = 0;
    for (int32_t& turned : ps.delta_angles) turned = 0;
    e.r.origin = at[n];
    sv::q3_link(game.space, e);
  }
  void heal() {
    g().ents[1].health = kFull;
    g().clients[1].ps.stats[gc::kQ3StatHealth] = kFull;
    g().clients[1].ps.stats[gc::kQ3StatArmor] = 0;
    g().clients[1].ps.stats[gc::kQ3StatMaxHealth] = kFull;
  }
  int32_t lost() const { return kFull - g().ents[1].health; }
  void tick(uint8_t buttons, int weapon, int frames = 1) {
    for (int f = 0; f < frames; ++f) {
      put(0);
      put(1);
      sh::Packet packets[2];
      ++sequence;
      for (int c = 0; c < 2; ++c) {
        packets[c].client = c;
        packets[c].sequence = sequence;
        sh::MoveCmd cmd;
        cmd.msec = 13;
        if (c == 0) {
          cmd.buttons = buttons;
          cmd.impulse = static_cast<uint8_t>(weapon);
        }
        for (sh::MoveCmd& held : packets[c].cmds) held = cmd;
      }
      r.frame(packets, 2);
    }
  }
  void take(int weapon) { tick(0, weapon, 120); }
  // One shot of `weapon`, and what flew landed: Bo's loss.
  int32_t one_shot(int weapon) {
    take(weapon);
    heal();
    tick(sh::kButtonAttack, weapon, 1);
    tick(0, weapon, 60);
    return lost();
  }
};

gc::Q3PlayerState fresh() {
  gc::Q3PlayerState ps{};
  ps.stats[gc::kQ3StatMaxHealth] = 100;
  ps.stats[gc::kQ3StatHealth] = 100;
  return ps;
}

bool take(gc::Q3PlayerState& ps, const char* name) {
  const int32_t row = gc::q3_find_item(name, true);
  if (!gc::q3_can_grab(gc::kQ3GameFreeForAll, row, false, ps, 0, &gc::kQ3WornOwn)) return false;
  int32_t health = ps.stats[gc::kQ3StatHealth];
  gc::Q3Pickup how;
  how.worn = &gc::kQ3WornOwn;
  gc::q3_pick_up(ps, health, row, how);
  return true;
}

}  // namespace

// Each of the nine slots holds the one of ours named for it, by our row, and none of ours stands in
// for two; past them (the grapple, Team Arena's guns) the game's own weapon is played.
TEST(each_slot_holds_one_of_ours) {
  const sv::Q3Wear* wear = sv::q3_wear("se");
  CHECK(wear != nullptr);
  if (wear == nullptr) return;
  CHECK(wear->by_row && wear->hits == &sh::kQ3Hits && wear->clock.swings);
  CHECK(wear->items == &gc::kQ3WornOwn);
  struct Slot {
    int weapon;
    std::string_view ours;
  };
  const Slot slots[] = {{gc::kQ3Gauntlet, "power_saw"},
                        {gc::kQ3Machinegun, "machine_gun"},
                        {gc::kQ3Railgun, "railgun"},
                        {gc::kQ3PlasmaGun, "plasma_rifle"},
                        {gc::kQ3Bfg, "room_clearer"},
                        {gc::kQ3Shotgun, "double_shotgun"},
                        {gc::kQ3GrenadeLauncher, "grenade_launcher"},
                        {gc::kQ3RocketLauncher, "rocket_launcher"},
                        {gc::kQ3LightningGun, "lightning_gun"}};
  int filled = 0;
  for (int w = 0; w < gc::kQ3WeaponCount; ++w) {
    CHECK((wear->arm[w] != nullptr) == !wear->own[w].empty());
    filled += wear->arm[w] != nullptr;
  }
  CHECK(filled == 9);
  for (const Slot& s : slots) {
    CHECK_MSG(wear->own[s.weapon] == s.ours, std::string(s.ours));
    const gc::OwnArm& arm = *gc::own_arm(s.ours);
    CHECK_MSG(wear->clock.refire_ms[s.weapon] == std::lround(arm.refire_s * 1000),
              std::string(s.ours));
    CHECK_MSG(wear->clock.cost[s.weapon] == arm.cost, std::string(s.ours));
  }
}

TEST(a_free_spectator_holds_nothing) {
  const sv::Q3Wear* wear = sv::q3_wear("se");
  gc::Q3PlayerState me{};
  me.weapon = gc::kQ3Machinegun;
  CHECK(sv::q3_holds_ours(wear, me));
  CHECK(!sv::q3_holds_ours(nullptr, me));
  me.persistant[gc::kQ3PersTeam] = gc::kQ3TeamSpectator;
  CHECK(!sv::q3_holds_ours(wear, me));
  me.persistant[gc::kQ3PersTeam] = gc::kQ3TeamRed;  // following a player: his state is read
  CHECK(sv::q3_holds_ours(wear, me));
  me.weapon = gc::kQ3WeaponNone;
  CHECK(!sv::q3_holds_ours(wear, me));
}

// What a bot aims by is what the rules fire: our speeds, fuse and blast.
TEST(a_bot_reads_our_shots_by_our_rows) {
  const sv::Q3Wear& wear = sv::kQ3WearsOwn;
  const sv::Q3WornShot rocket = sv::q3_worn_shot(*wear.arm[gc::kQ3RocketLauncher], true);
  const gc::OwnArm& r = *gc::own_arm("rocket_launcher");
  CHECK(rocket.speed == r.speed && rocket.damage == static_cast<int32_t>(r.damage));
  CHECK(rocket.radius == r.splash + 40 && !rocket.falls);
  const sv::Q3WornShot grenade = sv::q3_worn_shot(*wear.arm[gc::kQ3GrenadeLauncher], true);
  const gc::OwnArm& g = *gc::own_arm("grenade_launcher");
  CHECK(grenade.speed == g.speed && grenade.damage == static_cast<int32_t>(g.splash));
  CHECK(grenade.fuse == g.life_s && grenade.falls);
}

// On the server each shot takes what our row says from who it meets.
TEST(our_shots_land_our_damage) {
  Stage d;
  CHECK(d.g().set.wear == &sv::kQ3WearsOwn);
  const int32_t rocket = d.one_shot(gc::kQ3RocketLauncher);
  CHECK_MSG(rocket == static_cast<int32_t>(gc::own_arm("rocket_launcher")->damage),
            std::to_string(rocket));
  d.at[1] = {-250 + 48, -250, 24};
  const gc::OwnArm& gun = *gc::own_arm("double_shotgun");
  const int32_t cut = d.one_shot(gc::kQ3Gauntlet);
  CHECK_MSG(cut == static_cast<int32_t>(gc::own_arm("power_saw")->damage), std::to_string(cut));
  const int32_t both = d.one_shot(gc::kQ3Shotgun);
  CHECK_MSG(both == static_cast<int32_t>(gun.damage) * gun.count, std::to_string(both));
  d.at[1] = {-50, -250, 24};
  const int32_t bolt = d.one_shot(gc::kQ3LightningGun);
  CHECK_MSG(bolt == static_cast<int32_t>(gc::own_arm("lightning_gun")->damage),
            std::to_string(bolt));
  CHECK(d.anna().ammo[gc::kQ3Shotgun] == 50 - gun.cost);
  struct Shot {
    int weapon;
    const char* ours;
  };
  for (const Shot& s : {Shot{gc::kQ3Machinegun, "machine_gun"}, Shot{gc::kQ3Railgun, "railgun"},
                        Shot{gc::kQ3PlasmaGun, "plasma_rifle"}, Shot{gc::kQ3Bfg, "room_clearer"}}) {
    const gc::OwnArm& a = *gc::own_arm(s.ours);
    const int32_t hit = d.one_shot(s.weapon);
    CHECK_MSG(hit == static_cast<int32_t>(a.damage), std::string(s.ours) + std::to_string(hit));
    CHECK_MSG(d.anna().ammo[s.weapon] == 50 - a.cost, s.ours);
  }
}

// The last shell alone fires one barrel: half the pellets, and no shell owed.
TEST(the_last_shell_fires_one_barrel) {
  Stage d;
  d.at[1] = {-250 + 48, -250, 24};
  d.anna().ammo[gc::kQ3Shotgun] = 1;
  const gc::OwnArm& gun = *gc::own_arm("double_shotgun");
  const int32_t one = d.one_shot(gc::kQ3Shotgun);
  CHECK_MSG(one == static_cast<int32_t>(gun.damage) * gun.count / 2, std::to_string(one));
  CHECK(d.anna().ammo[gc::kQ3Shotgun] == 0);
}

// A grenade of ours flies at our speed and goes off at our fuse, off the walls as this game's own.
TEST(our_grenade_flies_and_goes_off_by_our_row) {
  Stage d;
  d.at[1] = {-250, 300, 24};
  d.take(gc::kQ3GrenadeLauncher);
  d.tick(sh::kButtonAttack, gc::kQ3GrenadeLauncher, 1);
  const auto flying = [&]() -> const sv::Q3Ent* {
    for (const sv::Q3Ent& e : d.g().ents)
      if (e.in_use && e.s.type == gc::kQ3KindMissile) return &e;
    return nullptr;
  };
  const sv::Q3Ent* e = flying();
  CHECK(e != nullptr && e->other_bounce == nullptr);
  if (e == nullptr) return;
  const float* v = e->s.pos.delta;
  const float speed = std::sqrt(v[0] * v[0] + v[1] * v[1]);  // it also rises, as in Quake
  const gc::OwnArm& row = *gc::own_arm("grenade_launcher");
  CHECK(std::fabs(v[2] - gc::kLentRise) < 2);
  CHECK_MSG(std::fabs(speed - row.speed) < 2, std::to_string(speed));
  const int32_t began = d.g().level.time;
  while (flying() != nullptr && d.g().level.time - began < 5000) d.tick(0, 0);
  const int32_t flew = d.g().level.time - began;
  CHECK_MSG(std::abs(flew - std::lround(row.life_s * 1000)) < 120, std::to_string(flew));
}

// Armour adds up at our points to our most; health at ours, the shard and the mega past 100.
TEST(armour_and_health_give_our_points) {
  gc::Q3PlayerState ps = fresh();
  CHECK(take(ps, "item_armor_shard"));
  CHECK(ps.stats[gc::kQ3StatArmor] == gc::own_armour("armour_shard")->points);
  CHECK(take(ps, "item_armor_combat"));
  CHECK(take(ps, "item_armor_body"));
  CHECK(ps.stats[gc::kQ3StatArmor] == gc::own_armour("armour_shard")->points +
                                          gc::own_armour("armour_light")->points +
                                          gc::own_armour("armour_medium")->points);
  CHECK(take(ps, "item_armor_body"));
  CHECK(ps.stats[gc::kQ3StatArmor] == gc::kOwnArmourMost);
  CHECK(!take(ps, "item_armor_shard"));

  CHECK(!take(ps, "item_health"));
  ps.stats[gc::kQ3StatHealth] = 50;
  CHECK(take(ps, "item_health"));
  CHECK(ps.stats[gc::kQ3StatHealth] == 50 + gc::own_health("health_medium")->points);
  CHECK(take(ps, "item_health_large") && ps.stats[gc::kQ3StatHealth] == 100);
  CHECK(take(ps, "item_health_mega"));
  CHECK(ps.stats[gc::kQ3StatHealth] == 100 + gc::own_health("health_mega")->points);
}

// Either launcher's box is our rockets, for both; no ammunition of ours goes past our own most.
TEST(a_box_of_our_rockets_feeds_both_launchers) {
  const gc::OwnAmmoRow& rockets = *gc::own_ammo(gc::OwnAmmoKind::rockets);
  for (const char* box : {"ammo_grenades", "ammo_rockets"}) {
    gc::Q3PlayerState ps = fresh();
    CHECK(take(ps, box));
    CHECK_MSG(ps.ammo[gc::kQ3GrenadeLauncher] == rockets.box, box);
    CHECK_MSG(ps.ammo[gc::kQ3RocketLauncher] == rockets.box, box);
    ps.ammo[gc::kQ3GrenadeLauncher] = rockets.most;
    CHECK_MSG(take(ps, box), box);  // the other launcher still has room
    CHECK_MSG(ps.ammo[gc::kQ3GrenadeLauncher] == rockets.most, box);
    ps.ammo[gc::kQ3RocketLauncher] = rockets.most;
    CHECK_MSG(!take(ps, box), box);
  }
  gc::Q3PlayerState ps = fresh();
  for (int k = 0; k < 40; ++k) take(ps, "ammo_shells");
  CHECK(ps.ammo[gc::kQ3Shotgun] == gc::own_ammo(gc::OwnAmmoKind::shells)->most);
  CHECK(take(ps, "ammo_slugs"));
  CHECK(ps.ammo[gc::kQ3Railgun] == gc::own_ammo(gc::OwnAmmoKind::slugs)->box);
  CHECK(take(ps, "ammo_bullets"));
  CHECK(ps.ammo[gc::kQ3Machinegun] == gc::own_ammo(gc::OwnAmmoKind::bullets)->box);
}

// A pack of cells feeds the three guns that burn them; the room clearer's own place holds two.
TEST(cells_feed_the_three_guns_that_burn_them) {
  const gc::OwnAmmoRow& cells = *gc::own_ammo(gc::OwnAmmoKind::cells);
  for (const char* box : {"ammo_cells", "ammo_lightning", "ammo_bfg"}) {
    gc::Q3PlayerState ps = fresh();
    CHECK_MSG(take(ps, box), box);
    const int gives = cells.box * (std::string_view(box) == "ammo_bfg" ? 2 : 1);
    for (const int w : {gc::kQ3LightningGun, gc::kQ3PlasmaGun, gc::kQ3Bfg})
      CHECK_MSG(ps.ammo[w] == gives, std::string(box) + " " + std::to_string(ps.ammo[w]));
  }
}

// Every row of ours names a place the game has.
TEST(every_row_is_a_place_of_the_games) {
  for (const gc::Q3WornItem& it : gc::kQ3WornOwn.items)
    CHECK_MSG(gc::q3_find_item(std::string(it.class_name).c_str(), true) > 0,
              std::string(it.class_name));
}
