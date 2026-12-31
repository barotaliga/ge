// Our own weapons, ammunition, armour and health in Quake II's places (`cr_items se` there, the
// server's `sv_wear se`): each of its eleven weapons is ours, a mission pack's stay its own; each
// of ours fires at its own clock with the shot its row says (classic/own_arsenal.hpp); boxes,
// armour and health give our amounts, up to our own most; and every other item stays the game's.
//
// ge:summary Tests our own weapons and items in Quake II's places
// ge:keywords test remix cr_items sv_wear q2 own-arsenal own-arms sq_own_arm sq_own_pick_up
// ge:keywords sq_worn_runs fire-clock pellets own-armour own-health
// ge:skill shooter testing
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/classic/lent_shots.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_own_arms.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/profiles/own_remix.hpp"

namespace sv = shooters_edge::server;
namespace pf = shooters_edge::profiles;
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

// Ana the shooter and Ben, each put back at his place before every frame.
struct Stage {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  int players = 1;
  sh::Vec3f at[2] = {{-600, 0, 24}, {600, 0, 24}};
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

void tick(Stage& d, uint8_t buttons, float pitch = 0, int impulse = 0) {
  for (int c = 0; c < d.players; c++) put(d.p(c), d.at[c]);
  sh::Packet packets[2];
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

std::unique_ptr<Stage> stage(const char* wear) {
  auto d = std::make_unique<Stage>();
  d->r = sv::q2_runner(sv::make_q2_server({}));
  d->r.console("deathmatch 1");
  d->r.console(std::string("set sv_wear \"") + wear + "\"");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = hall();
  std::string error;
  CHECK_MSG(d->r.start(spec, error), error);
  d->r.connect(0, "Ana", false, false);
  tick(*d, 0);
  d->r.connect(1, "Ben", false, false);
  d->players = 2;
  for (int i = 0; i < 160; i++) tick(*d, 0);
  return d;
}

int ammo(const sv::SqBody& b, sv::SqAmmo a) { return b.ammo[static_cast<int>(a)]; }

// The server's seconds between two shots with attack held, by the ammunition spent.
double clock_of(Stage& d, sv::SqAmmo a) {
  double first = -1, last = -1;
  int had = ammo(d.p(0).body, a), shots = 0;
  for (int i = 0; i < 700 && shots < 5; i++) {
    tick(d, sh::kButtonAttack, -60);
    const int has = ammo(d.p(0).body, a);
    if (has == had) continue;
    had = has;
    last = d.s().level_time;
    if (shots++ == 0) first = last;
  }
  CHECK(shots == 5);
  for (int i = 0; i < 40; i++) tick(d, 0, -60);
  return (last - first) / 4;
}

void arm(Stage& d, const char* item, int key, sv::SqWeapon weapon) {
  CHECK_MSG(sv::sq_pick_up(sv::sq_item(item), d.p(0).body, true, 0, 0), item);
  for (int i = 0; i < 90; i++) tick(d, 0, 0, key);
  CHECK_MSG(d.p(0).hand.weapon == static_cast<int>(weapon), item);
}

struct Gun {
  const char* item;
  int key;
  sv::SqWeapon weapon;
  sv::SqAmmo ammo;
  const char* ours;
};
constexpr Gun kGuns[] = {
    {"weapon_shotgun", 2, sv::SqWeapon::shotgun, sv::SqAmmo::shells, "shotgun"},
    {"weapon_supershotgun", 3, sv::SqWeapon::super_shotgun, sv::SqAmmo::shells, "double_shotgun"},
    {"weapon_grenadelauncher", 6, sv::SqWeapon::grenade_launcher, sv::SqAmmo::grenades,
     "grenade_launcher"},
    {"weapon_rocketlauncher", 7, sv::SqWeapon::rocket_launcher, sv::SqAmmo::rockets,
     "rocket_launcher"},
    {"weapon_machinegun", 4, sv::SqWeapon::machinegun, sv::SqAmmo::bullets, "machine_gun"},
    {"weapon_chaingun", 5, sv::SqWeapon::chaingun, sv::SqAmmo::bullets, "minigun"},
    {"weapon_hyperblaster", 8, sv::SqWeapon::hyperblaster, sv::SqAmmo::cells, "plasma_rifle"},
    {"weapon_railgun", 9, sv::SqWeapon::railgun, sv::SqAmmo::slugs, "railgun"},
    {"weapon_bfg", 10, sv::SqWeapon::bfg, sv::SqAmmo::cells, "room_clearer"},
};

}  // namespace

TEST(quake_iis_rules_take_ours_by_their_place) {
  const pf::OwnRemix* own = pf::own_remix("q2");
  CHECK(own != nullptr && own->worn);
  const auto lines = pf::own_remix_lines(*own);
  CHECK(lines.size() == 1 && lines[0] == "set sv_wear \"se\"");
  auto d = stage("se");
  CHECK(d->s().worn_ours && d->p(0).body.ours);
  CHECK(d->s().worn_arms == sv::SqArsenal::own);
  auto game = stage("");
  CHECK(!game->s().worn_ours && !game->p(0).body.ours);
}

// Each of the game's eleven is one of ours; a mission pack's stays the pack's.
TEST(one_of_ours_stands_for_one_weapon) {
  int ours = 0;
  for (int w = 0; w < sv::kSqWeaponCount; w++) {
    const gc::OwnArm* a = sv::sq_own_arm(w);
    if (a == nullptr) {
      const auto f = sv::sq_worn_runs(w, true), g = sv::sq_worn_runs(w, false);
      CHECK_MSG(f.last_fire == g.last_fire, sv::kSqWeapons[w].name);
      continue;
    }
    ours++;
    for (int v = 0; v < w; v++) CHECK(sv::sq_own_arm(v) != a);
  }
  CHECK(ours == 11);
}

TEST(ours_fire_at_our_clock_for_our_rounds) {
  for (const Gun& g : kGuns) {
    auto d = stage("se");
    arm(*d, g.item, g.key, g.weapon);
    const gc::OwnArm& a = *gc::own_arm(g.ours);
    const int had = 6 * a.cost;
    d->p(0).body.ammo[static_cast<int>(g.ammo)] = had;
    const double between = clock_of(*d, g.ammo);
    CHECK_MSG(std::fabs(between - static_cast<double>(a.refire_s)) < 0.051,
              std::string(g.ours) + " fires each " + std::to_string(between) + " s");
    // The minigun's barrels run down after the trigger is let go: one shot more leaves them.
    const int shots = g.weapon == sv::SqWeapon::chaingun ? 6 : 5;
    CHECK_MSG(ammo(d->p(0).body, g.ammo) == had - shots * a.cost, g.ours);
  }
}

// What each shot takes of who it meets at a hand's breadth: a bullet, a bolt, the rail, the ball.
TEST(the_other_guns_land_our_damage) {
  for (size_t k = 4; k < std::size(kGuns); k++) {
    const Gun& g = kGuns[k];
    auto d = stage("se");
    arm(*d, g.item, g.key, g.weapon);
    const gc::OwnArm& a = *gc::own_arm(g.ours);
    d->p(0).body.ammo[static_cast<int>(g.ammo)] = a.cost;
    d->at[1] = {-540, 0, 24};
    for (int i = 0; i < 20; i++) tick(*d, 0);
    d->p(1).health = 1000, d->p(1).body.max_health = 1000;  // none of it wears off
    for (int i = 0; i < 120 && ammo(d->p(0).body, g.ammo) == a.cost; i++)
      tick(*d, sh::kButtonAttack);
    for (int i = 0; i < 60; i++) tick(*d, 0);
    const float lost = 1000 - d->p(1).health;
    CHECK_MSG(lost == static_cast<float>(a.count) * a.damage,
              std::string(g.ours) + " took " + std::to_string(lost));
  }
}

// The pistol, always carried: no rounds, one bullet a shot, at its own clock.
TEST(our_pistol_needs_no_rounds) {
  auto d = stage("se");
  for (int i = 0; i < 60; i++) tick(*d, 0, 0, 1);
  CHECK(d->p(0).hand.weapon == static_cast<int>(sv::SqWeapon::blaster));
  const gc::OwnArm& a = *gc::own_arm("pistol");
  d->at[1] = {-540, 0, 24};
  for (int i = 0; i < 20; i++) tick(*d, 0);
  d->p(1).health = 1000;
  const double began = d->s().level_time;
  while (d->s().level_time - began < 3) tick(*d, sh::kButtonAttack);
  const auto shots = static_cast<double>((1000 - d->p(1).health) / a.damage);
  CHECK_MSG(std::fabs(shots - 3 / static_cast<double>(a.refire_s)) <= 1.5, std::to_string(shots));
}

TEST(what_flies_carries_our_numbers) {
  for (const Gun& g : {kGuns[2], kGuns[3]}) {
    auto d = stage("se");
    arm(*d, g.item, g.key, g.weapon);
    d->p(0).body.ammo[static_cast<int>(g.ammo)] = 5;
    const gc::OwnArm& a = *gc::own_arm(g.ours);
    const sv::Q2Missile* flew = nullptr;
    for (int i = 0; i < 20 && flew == nullptr; i++) {
      tick(*d, sh::kButtonAttack);
      for (const sv::Q2Missile& m : d->s().missiles)
        if (m.live) flew = &m;
    }
    CHECK_MSG(flew != nullptr, g.ours);
    if (flew == nullptr) continue;
    CHECK_MSG(std::fabs(flew->velocity.x - a.speed) < 12, std::to_string(flew->velocity.x));
    // Thrown as in every other game: straight along the aim, a grenade with its rise and no more.
    const bool lobbed = a.shot == gc::OwnShot::grenade;
    CHECK_MSG(std::fabs(flew->velocity.y) < 6, std::to_string(flew->velocity.y));
    if (lobbed) CHECK(flew->velocity.z > gc::kLentRise - 40 && flew->velocity.z <= gc::kLentRise);
    CHECK_MSG(flew->radius_damage == static_cast<int>(a.splash) &&
                  std::fabs(flew->radius - gc::lent_blast_reach(a.splash)) < 0.5f,
              g.ours);
  }
}

// At a hand's breadth every pellet lands: the shot takes each one's damage.
TEST(our_shotguns_pellets_each_take_their_damage) {
  auto d = stage("se");
  arm(*d, "weapon_shotgun", 2, sv::SqWeapon::shotgun);
  d->at[1] = {-550, 0, 24};
  for (int i = 0; i < 20; i++) tick(*d, 0);
  const float before = d->p(1).health;
  const int had = ammo(d->p(0).body, sv::SqAmmo::shells);
  for (int i = 0; i < 20 && ammo(d->p(0).body, sv::SqAmmo::shells) == had; i++)
    tick(*d, sh::kButtonAttack);
  const gc::OwnArm& a = *gc::own_arm("shotgun");
  CHECK_MSG(before - d->p(1).health == static_cast<float>(a.count) * a.damage,
            std::to_string(before - d->p(1).health));
}

// Health over the full goes a point a second, a stim's too.
TEST(health_over_the_full_goes_again) {
  auto d = stage("se");
  for (int i = 0; i < 40; i++) tick(*d, 0);
  sv::Q2Player& p = d->p(0);
  p.health = 110;
  const double began = d->s().level_time;
  while (d->s().level_time - began < 3.05) tick(*d, 0);
  CHECK_MSG(p.health >= 106 && p.health <= 108, std::to_string(p.health));
  auto game = stage("");
  game->p(0).health = 110;
  for (int i = 0; i < 160; i++) tick(*game, 0);
  CHECK(game->p(0).health == 110);  // the game's own stays
}

TEST(items_give_our_amounts_up_to_our_most) {
  sv::SqBody b = sv::sq_new_body();
  sv::sq_own_body(b);
  const auto take = [&b](const char* item) {
    return sv::sq_pick_up(sv::sq_item(item), b, true, 0, 0);
  };
  CHECK(take("ammo_shells") &&
        ammo(b, sv::SqAmmo::shells) == gc::own_ammo(gc::OwnAmmoKind::shells)->box);
  for (int i = 0; i < 20; i++) take("ammo_shells");
  CHECK(!take("ammo_shells"));
  CHECK(ammo(b, sv::SqAmmo::shells) == gc::own_ammo(gc::OwnAmmoKind::shells)->most);
  CHECK(take("ammo_rockets") &&
        ammo(b, sv::SqAmmo::rockets) == gc::own_ammo(gc::OwnAmmoKind::rockets)->box);

  CHECK(take("ammo_bullets") &&
        ammo(b, sv::SqAmmo::bullets) == gc::own_ammo(gc::OwnAmmoKind::bullets)->box);
  CHECK(take("ammo_slugs") &&
        ammo(b, sv::SqAmmo::slugs) == gc::own_ammo(gc::OwnAmmoKind::slugs)->box);

  CHECK(take("item_armor_shard") && b.armour_count == 5);
  CHECK(take("item_armor_jacket") && b.armour_count == 55);
  CHECK(take("item_armor_combat") && b.armour_count == 155);
  CHECK(take("item_armor_body") && b.armour_count == gc::kOwnArmourMost);
  CHECK(!take("item_armor_shard"));

  b.health = 80;
  CHECK(take("item_health") && b.health == 95);
  CHECK(take("item_health_large") && b.health == 100);
  CHECK(!take("item_health"));
  CHECK(take("item_health_small") && b.health == 110);  // a stim goes over
  CHECK(take("item_health_mega") && b.health == gc::kOwnHealthOver);
  CHECK(!take("item_health_small"));

  // What is not ours stays the game's own.
  sv::SqBody game = sv::sq_new_body();
  for (const char* item : {"item_quad", "item_adrenaline"})
    CHECK_MSG(sv::sq_pick_up(sv::sq_item(item), game, true, 0, 0) == take(item), item);
}
