// Quake III Arena's weapons in Quake II's rules (classic remix's `cr_items q3`, M65t): with
// `sv_wear q3` the rules hold Quake III Arena's nine weapons whole. A spawn has the gauntlet, the
// machinegun and 100 bullets; the machinegun fires each 0.1 s, the shotgun each second, the
// lightning gun twice a step; a rail goes through one player into the next; a rocket flies at 900
// and kills in Quake III Arena's words; the items give its weapons and amounts; and its shots and
// blasts land on a player by its own hit set (a box 30 wide, a blast by the share of its radius).
//
// ge:summary Tests Quake III Arena's weapons fired whole by Quake II's rules under classic remix
// ge:keywords test remix cr_items sv_wear q3-arms arena-weapons rail-through hit-set blast-points
// ge:skill shooter testing
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/server/q2_arena_arms.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace sv = shooters_edge::server;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gc = ge::classic;

namespace {

// A wide floor, one start facing +x.
std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -1024, -16}, hi[3] = {1024, 1024, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "0"}};
  w.entities.push_back(start);
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, map.get(), &error),
            error);
  return map;
}

constexpr int kMost = 3;
// Where each player is kept: Ana the shooter, Ben and Cal far ahead and apart until a test
// places them.
struct Stage {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  int players = 2;
  sh::Vec3f at[kMost] = {{-600, 0, 24}, {600, 0, 24}, {600, 300, 24}};
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p(int i) const { return s().players[i]; }
};

void put(sv::Q2Player& p, sh::Vec3f at) {
  p.move.origin[0] = static_cast<int16_t>(at.x * 8);
  p.move.origin[1] = static_cast<int16_t>(at.y * 8);
  p.move.origin[2] = static_cast<int16_t>(at.z * 8);
  for (auto& v : p.move.velocity) v = 0;
  for (int16_t& v : p.move.delta_angles) v = 0;
  p.forced = false;
}

// One server frame with everyone put in place first; Ana's buttons, pitch and impulse.
void tick(Stage& d, uint8_t buttons, float pitch = 0, int impulse = 0) {
  for (int c = 0; c < d.players; c++) put(d.p(c), d.at[c]);
  sh::Packet packets[kMost];
  ++d.sequence;
  for (int c = 0; c < d.players; c++) {
    packets[c].client = c;
    packets[c].sequence = d.sequence;
    sh::MoveCmd cmd;
    cmd.msec = 13;
    if (c == 0) {
      cmd.buttons = buttons;
      cmd.angles = {pitch, 0, 0};
      cmd.impulse = static_cast<uint8_t>(impulse);
    }
    packets[c].cmds[0] = packets[c].cmds[1] = packets[c].cmds[2] = cmd;
  }
  d.r.frame(packets, d.players);
}

std::unique_ptr<Stage> stage(const char* wear = "q3", int players = 2) {
  auto d = std::make_unique<Stage>();
  d->r = sv::q2_runner(sv::make_q2_server({}));
  d->r.console("deathmatch 1");
  d->r.console(std::string("set sv_wear \"") + wear + "\"");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = hall();
  std::string error;
  CHECK_MSG(d->r.start(spec, error), error);
  static constexpr const char* kNames[kMost] = {"Ana", "Ben", "Cal"};
  d->players = 1;
  d->r.connect(0, kNames[0], false, false);
  tick(*d, 0);
  for (int c = 1; c < players; c++) {
    d->r.connect(c, kNames[c], false, false);
    d->players = c + 1;
    tick(*d, 0);  // off the one start before the next arrives
  }
  for (int i = 0; i < 160; i++) tick(*d, 0);
  return d;
}

bool listed(const std::vector<std::string>& names, std::string_view name) {
  for (const std::string& n : names)
    if (n == name) return true;
  return false;
}

int ammo(const sv::Q2Player& p, sv::SqAmmo a) { return p.body.ammo[static_cast<int>(a)]; }

// Holds attack for `seconds` of the server's time; the ammunition spent.
int hold(Stage& d, sv::SqAmmo a, double seconds, float pitch = -60) {
  const int had = ammo(d.p(0), a);
  const double began = d.s().level_time;
  while (d.s().level_time - began < seconds - 1e-6) tick(d, sh::kButtonAttack, pitch);
  for (int i = 0; i < 40; i++) tick(d, 0, pitch);  // let go: the hand comes to rest
  return had - ammo(d.p(0), a);
}

// Ana takes `item` and brings the weapon on key `key` to her hand.
void arm(Stage& d, const char* item, int key, sv::SqWeapon weapon) {
  CHECK_MSG(sv::sq_pick_up(sv::sq_item(item), d.p(0).body, true, 0, 0), item);
  for (int i = 0; i < 60; i++) tick(d, 0, 0, key);
  CHECK_MSG(d.p(0).hand.weapon == int(weapon), item);
}

}  // namespace

// The spawn's kit is Quake III Arena's: the gauntlet and the machinegun, 100 bullets, the
// machinegun in hand; its models and sounds are registered and Quake II's weapons are not.
TEST(a_spawn_holds_the_gauntlet_and_the_machinegun) {
  auto d = stage();
  const sv::Q2Player& p = d->p(0);
  CHECK(d->s().worn_arms == sv::SqArsenal::arena && p.body.worn == sv::SqArsenal::arena);
  CHECK(p.hand.weapon == int(sv::SqWeapon::q3_machinegun));
  CHECK(ammo(p, sv::SqAmmo::bullets) == 100);
  CHECK(sv::sq_holds(p.body, int(sv::SqWeapon::q3_gauntlet)));
  CHECK(!sv::sq_holds(p.body, int(sv::SqWeapon::blaster)));
  CHECK(!sv::sq_holds(p.body, int(sv::SqWeapon::q3_railgun)));
  CHECK(!sv::sq_holds(p.body, int(sv::SqWeapon::q1_axe)));
  const sv::RulesWorld& w = d->s().world;
  for (const char* name : {"models/weapons2/machinegun/machinegun.md3",
                           "models/weapons2/railgun/railgun.md3", "models/ammo/rocket/rocket.md3"})
    CHECK_MSG(listed(w.models, name), name);
  CHECK(!listed(w.models, "models/weapons/v_blast/tris.md2"));
  CHECK(!listed(w.models, "progs/v_axe.mdl"));
  CHECK(listed(w.sounds, "weapons/machinegun/machgf1b.wav"));
  CHECK(!listed(w.sounds, "weapons/blastf1a.wav"));
  // Quake II's own rules hold none of them, and register none.
  auto own = stage("");
  CHECK(own->s().worn_arms == sv::SqArsenal::own);
  CHECK(!sv::sq_holds(own->p(0).body, int(sv::SqWeapon::q3_machinegun)));
  CHECK(!listed(own->s().world.models, "models/weapons2/machinegun/machinegun.md3"));
}

// Each weapon fires by its own clock in steps of the hand: the machinegun a bullet each 0.1 s,
// the shotgun a shell each second, the lightning gun two cells a step.
TEST(the_arenas_weapons_fire_by_their_own_clocks) {
  auto d = stage();
  const int bullets = hold(*d, sv::SqAmmo::bullets, 2.0);
  CHECK_MSG(bullets >= 19 && bullets <= 21, "bullets " + std::to_string(bullets));
  arm(*d, "weapon_shotgun", 3, sv::SqWeapon::q3_shotgun);
  const int shells = hold(*d, sv::SqAmmo::shells, 4.5);
  CHECK_MSG(shells == 5, "shells " + std::to_string(shells));
  arm(*d, "weapon_chaingun", 6, sv::SqWeapon::q3_lightning);
  const int cells = hold(*d, sv::SqAmmo::cells, 2.0);
  CHECK_MSG(cells >= 38 && cells <= 42, "cells " + std::to_string(cells));
  // Each row's period is its clock in tenths.
  for (int w = sv::kSqArenaFirst; w < sv::kSqWeaponCount; w++) {
    const sv::SqWeaponRow& r = sv::kSqWeapons[w];
    const int32_t clock = gc::q3_arm(gc::kQ3Gauntlet + w - sv::kSqArenaFirst).refire_ms;
    const int period = r.fire_to > r.fire_from ? 1 : r.last_fire - r.last_activate + 1;
    CHECK_MSG(period == (clock <= 100 ? 1 : clock / 100), r.name);
    CHECK(r.arsenal == sv::SqArsenal::arena);
  }
}

// The rail: 100 to each player on its line, through the first into the next, in its own words.
TEST(a_rail_goes_through_one_player_into_the_next) {
  auto d = stage("q3", 3);
  arm(*d, "weapon_railgun", 7, sv::SqWeapon::q3_railgun);
  CHECK(ammo(d->p(0), sv::SqAmmo::slugs) == 10);
  d->at[0] = {-200, 0, 24};
  d->at[1] = {0, 0, 24};
  d->at[2] = {100, 0, 24};
  for (int i = 0; i < 20; i++) tick(*d, 0);
  CHECK(d->p(1).alive && d->p(2).alive);
  for (int i = 0; i < 4 && (d->p(1).alive || d->p(2).alive); i++) tick(*d, sh::kButtonAttack);
  CHECK(!d->p(1).alive && !d->p(2).alive);
  CHECK(ammo(d->p(0), sv::SqAmmo::slugs) == 9);
  CHECK(sv::sq_obituary("Ben", "Ana", false, int(sv::SqWeapon::q3_railgun), 0, "male") ==
        "Ben was railed by Ana");
}

// A rocket at Ben 200 ahead: it flies at 900 from the muzzle and its 100 kills him.
TEST(the_arenas_rocket_flies_at_900_and_kills) {
  auto d = stage();
  arm(*d, "weapon_rocketlauncher", 5, sv::SqWeapon::q3_rocket_launcher);
  d->at[0] = {-200, 0, 24};
  d->at[1] = {0, 0, 24};
  for (int i = 0; i < 20; i++) tick(*d, 0);
  bool flew = false;
  for (int i = 0; i < 4 && !flew; i++) {
    tick(*d, sh::kButtonAttack);
    for (const sv::Q2Missile& m : d->s().missiles)
      if (m.live && m.kind == sv::SqShot::q3_rocket) {
        flew = true;
        CHECK(m.velocity.x == 900 && m.velocity.y == 0);
        CHECK(m.damage == 100 && m.radius_damage == 100 && m.radius == 120);
      }
  }
  CHECK(flew);
  for (int i = 0; i < 80 && d->p(1).alive; i++) tick(*d, 0);
  CHECK(!d->p(1).alive);
  CHECK(sv::sq_obituary("Ben", "Ana", false, int(sv::SqWeapon::q3_rocket_launcher), 0, "male") ==
        "Ben ate Ana's rocket");
}

// The items give Quake III Arena's weapon of their role and its own amounts.
TEST(quake_ii_items_give_the_arenas_weapons_and_amounts) {
  sv::SqBody b = sv::sq_new_body();
  sv::sq_arena_body(b);
  const auto has = [&b](sv::SqAmmo a) { return b.ammo[int(a)]; };
  CHECK(sv::sq_pick_up(sv::sq_item("weapon_shotgun"), b, true, 0, 0));
  CHECK(sv::sq_holds(b, int(sv::SqWeapon::q3_shotgun)) && has(sv::SqAmmo::shells) == 10);
  CHECK(sv::sq_pick_up(sv::sq_item("weapon_machinegun"), b, true, 0, 0));
  CHECK(has(sv::SqAmmo::bullets) == 140);  // a spawn's 100 and the gun's 40
  CHECK(sv::sq_pick_up(sv::sq_item("weapon_hyperblaster"), b, true, 0, 0));
  CHECK(sv::sq_holds(b, int(sv::SqWeapon::q3_plasma)) && has(sv::SqAmmo::cells) == 50);
  CHECK(sv::sq_best_weapon(b) == int(sv::SqWeapon::q3_plasma));
  CHECK(sv::sq_pick_up(sv::sq_item("weapon_bfg"), b, true, 0, 0));
  CHECK(sv::sq_holds(b, int(sv::SqWeapon::q3_bfg)) && has(sv::SqAmmo::cells) == 70);
  CHECK(sv::sq_pick_up(sv::sq_item("ammo_cells"), b, true, 0, 0));
  CHECK(has(sv::SqAmmo::cells) == 100);
  CHECK(sv::sq_pick_up(sv::sq_item("ammo_grenades"), b, true, 0, 0));
  CHECK(has(sv::SqAmmo::grenades) == 5 && !sv::sq_holds(b, int(sv::SqWeapon::hand_grenade)));
  CHECK(sv::sq_best_weapon(b) == int(sv::SqWeapon::q3_bfg));
  b.ammo[int(sv::SqAmmo::cells)] = b.ammo[int(sv::SqAmmo::shells)] = 0;
  b.ammo[int(sv::SqAmmo::bullets)] = 0;
  CHECK(sv::sq_best_weapon(b) == int(sv::SqWeapon::q3_gauntlet));
  // The amounts are the game's own item table's.
  const auto own = [](const char* cls) {
    return gc::q3_items()[size_t(gc::q3_find_item(cls))].quantity;
  };
  const auto gives = [](const char* cls) { return sv::sq_arena_take(sv::sq_item(cls)).amount; };
  CHECK(gives("weapon_shotgun") == own("weapon_shotgun"));
  CHECK(gives("weapon_machinegun") == own("weapon_machinegun"));
  CHECK(gives("weapon_chaingun") == own("weapon_lightning"));
  CHECK(gives("weapon_grenadelauncher") == own("weapon_grenadelauncher"));
  CHECK(gives("weapon_rocketlauncher") == own("weapon_rocketlauncher"));
  CHECK(gives("weapon_hyperblaster") == own("weapon_plasmagun"));
  CHECK(gives("weapon_railgun") == own("weapon_railgun"));
  CHECK(gives("weapon_bfg") == own("weapon_bfg"));
  for (const char* cls :
       {"ammo_shells", "ammo_bullets", "ammo_grenades", "ammo_rockets", "ammo_cells", "ammo_slugs"})
    CHECK_MSG(gives(cls) == own(cls), cls);
}

// The hit set goes with the weapons: Quake III Arena's rail passes a player half a unit inside
// Quake II's box (32 wide) because its own set's box is 30 wide, and meets him half a unit
// inside that; a blast of 100 with a radius of 120, 60 units from his box, takes 50 by the
// share of the radius left, where Quake II's own rocket's takes 100 less half the way to his
// middle.
TEST(the_arenas_shots_and_blasts_land_by_its_own_hit_set) {
  CHECK(shooters_edge::profiles::remix_hits("q2", "q3") == &sh::kQ3Hits);
  CHECK(shooters_edge::profiles::remix_hits("q3", "q2") == &sh::kQ2Hits);  // and Quake II's there
  for (const float aside : {15.5f, 14.5f}) {
    auto d = stage();
    arm(*d, "weapon_railgun", 7, sv::SqWeapon::q3_railgun);
    d->at[0] = {-200, 0, 24};
    d->at[1] = {0, aside, 24};
    for (int i = 0; i < 20; i++) tick(*d, 0);
    for (int i = 0; i < 4; i++) tick(*d, sh::kButtonAttack);
    CHECK_MSG(d->p(1).alive == (aside > 15), "aside " + std::to_string(aside));
  }
  auto d = stage();
  d->at[1] = {0, 0, 24};
  for (int i = 0; i < 20; i++) tick(*d, 0);
  const sh::Vec3f at{76, 0, 24};  // 60 from his box's side, 76 and a little from his middle
  sv::fight_blast(d->s(), at, 0, 100, 120, int(sv::SqWeapon::q3_rocket_launcher));
  CHECK_MSG(d->p(1).health == 50, std::to_string(d->p(1).health));
  CHECK(d->p(1).move.velocity[0] < 0);  // pushed away from it
  d->p(1).health = 100;
  d->p(1).body.health = 100;
  sv::fight_blast(d->s(), at, 0, 100, 120, int(sv::SqWeapon::rocket_launcher));
  CHECK_MSG(d->p(1).health == 39, std::to_string(d->p(1).health));
}

// The arsenal's message: a body that holds a row past 32 sends those rows after the ammunition,
// told by the top bit of the kinds' count; a body of the game's own is written as it always was.
TEST(the_arsenal_message_carries_the_rows_past_32) {
  namespace cn = shooters_edge::net;
  sv::SqBody b = sv::sq_new_body();
  const size_t plain = 5 + 2 * size_t(sv::kSqAmmoKinds - 1);
  const std::vector<uint8_t> own = cn::q2_arsenal_message(b);
  CHECK(own.size() == plain && own[4] == sv::kSqAmmoKinds);
  sv::sq_arena_body(b);
  CHECK(sv::sq_pick_up(sv::sq_item("weapon_railgun"), b, true, 0, 0));  // row 34
  const std::vector<uint8_t> m = cn::q2_arsenal_message(b);
  CHECK(m.size() == plain + 4);
  if (m.size() != plain + 4) return;
  CHECK(m[4] == (sv::kSqAmmoKinds | cn::kArsenalMoreRows));
  uint64_t held = 0;
  for (int k = 0; k < 4; k++) held |= uint64_t{m[size_t(k)]} << (8 * k);
  for (int k = 0; k < 4; k++) held |= uint64_t{m[plain + size_t(k)]} << (32 + 8 * k);
  CHECK(held == (uint64_t{1} << int(sv::SqWeapon::q3_gauntlet) |
                 uint64_t{1} << int(sv::SqWeapon::q3_machinegun) |
                 uint64_t{1} << int(sv::SqWeapon::q3_railgun)));
}
