// Quake III Arena's weapons in Quake II's rules (q2_arena_arms.hpp).
//
// ge:summary Quake III Arena's nine weapons fired whole by Quake II's rules: kit, items, shots
// ge:keywords q3-arms arena-weapons remix-weapons arena_fire arena_missile sq_arena_take
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q3_arms_test.cpp
#include "shooters_edge/q2/server/q2_arena_arms.hpp"

#include <array>
#include <string_view>

#include "core/prng.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/q2/server/q2_map.hpp"
#include "shooters_edge/q2/server/q2_monsters.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q2/server/q2_stats.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/q3/defs/q3_arm_strings.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#endif

namespace shooters_edge::server {

SqWornTake sq_worn_take(SqArsenal worn, int item) {
  return worn == SqArsenal::quake   ? sq_quake_take(item)
         : worn == SqArsenal::arena ? sq_arena_take(item)
                                    : SqWornTake{};
}

#if SE_BUILT_Q3

namespace gc = ge::classic;

namespace {

constexpr int kMostAmmo = 200;      // of each kind
constexpr int kSpawnBullets = 100;  // a spawn's machinegun's
constexpr int kBeamsAStep = 2;      // the lightning gun's clock is half a step of the hand
constexpr float kPrestep = float(gc::kQ3MissilePrestepMs) * 0.001f;
// What Quake II's wire draws for them.
constexpr const char* kBlood = "te_blood";
constexpr const char* kBulletMark = "te_gunshot";
constexpr const char* kPelletMark = "te_shotgun";
constexpr const char* kRailTrail = gc::kQ3RailLine;  // its own, to our client alone
constexpr const char* kBeam = "te_heatbeam";

int at(SqAmmo a) { return static_cast<int>(a); }

sh::Vec3f origin_of(const Q2Player& p) {
  return {float(p.move.origin[0]) * 0.125f, float(p.move.origin[1]) * 0.125f,
          float(p.move.origin[2]) * 0.125f};
}

// The weapon of Quake III Arena's row `w` is.
int32_t arm_of(int w) { return gc::kQ3Gauntlet + (w - kSqArenaFirst); }

sh::Vec3f unit(sh::Vec3f v) {
  const float n = sh::length(v);
  return n > 0 ? v * (1 / n) : v;
}

// The hit set these weapons bring here: their lines meet a player by Quake III Arena's rules.
const sh::HitRules& kArenaHits = *profiles::remix_hits("q2", "q3");

bool infinite(const Q2Server& s) { return fight_anyflag(s, 8192) || fight_midair(s); }

// A blow from `slot`'s weapon `w` on what line `l` met: a player, a monster or a shootable map
// entity; blood where it bleeds, `wall` (when given) where it does not. True when it met a body.
bool strike(Q2Server& s, int slot, const Line& l, sh::Vec3f dir, int damage, int w,
            const char* wall) {
  if (l.player >= 0) {
    fight_hurt(s, l.player, slot, dir, damage, damage, w);
    fight_effect(s, kBlood, l.end, l.normal);
    return true;
  }
  if (l.fraction >= 1 || l.sky) return false;
  const bool body = l.mover >= 0 && monster_index(s, l.mover) >= 0;
  if (l.mover >= 0) map_damage(s, l.mover, slot, damage, dir, false, &l.end);
  if (body) {
    fight_effect(s, kBlood, l.end, l.normal);
    return true;
  }
  if (wall != nullptr) fight_effect(s, wall, l.end, l.normal);
  monster_noise(s, slot, l.end, true);
  return false;
}

// A whole number below `below` from the rules' stream.
int32_t draw(Q2Server& s, double below) {
  return static_cast<int32_t>(ge::core::next(s.rng) * below);
}

// The rail: a line through up to `kQ3RailMaxHits` players, each harmed, to the first thing solid.
void rail(Q2Server& s, int slot, sh::Vec3f from, const sh::ViewAxes& ax, int damage, int w) {
  const sh::Vec3f forward = ax.forward;
  const sh::Vec3f to = from + forward * gc::kQ3RailReach;
  uint32_t skip = 1u << slot;
  Line l;
  for (int hits = 0;; hits++) {
    l = fight_line(s, from, to, skip);
    if (l.player < 0 || hits + 1 >= gc::kQ3RailMaxHits) break;
    strike(s, slot, l, forward, damage, w, nullptr);
    skip |= 1u << l.player;
  }
  strike(s, slot, l, forward, damage, w, nullptr);
  // Its trail from nearer the drawn gun.
  const sh::Vec3f start = from + ax.right * gc::kQ3RailTrailBeside + ax.up * gc::kQ3RailTrailBelow;
  fight_line_effect(s, kRailTrail, start, l.end, slot + 1);
}

// The missile of `weapon` launched from `muzzle` along `forward`, already 50 ms on its way.
void launch(Q2Server& s, int slot, SqShot kind, int32_t weapon, sh::Vec3f muzzle, sh::Vec3f forward,
            int quad, int w) {
  Q2Missile* m = fight_new_missile(s);
  if (m == nullptr) return;
  const gc::Q3Missile row = gc::q3_missile(weapon);
  const gc::Q3Trajectory tr = gc::q3_launch(weapon, muzzle, forward, 0);
  *m = Q2Missile{};
  m->live = true;
  m->kind = kind;
  m->owner = slot;
  m->weapon = w;
  m->velocity = {tr.delta[0], tr.delta[1], tr.delta[2]};
  m->origin = muzzle + m->velocity * kPrestep;
  m->dies_at = s.level_time + double(row.life_ms) * 0.001;
  m->fired_z = origin_of(s.players[slot]).z;
  m->damage = row.damage * quad;
  m->radius_damage = row.blast * quad;
  m->radius = float(row.radius);
}

// A blast where missile `m` is: its radius damage to all near (`ignore` and `ignore_entity`, the
// one it hit, left out), the missile gone.
void burst(Q2Server& s, Q2Missile& m, sh::Vec3f where, int ignore = -1, int ignore_entity = -1) {
  fight_blast(s, where, m.owner, m.radius_damage, m.radius, m.weapon, ignore, false, ignore_entity);
  fight_effect(s,
               m.kind == SqShot::q3_grenade  ? "te_grenade_explosion"
               : m.kind == SqShot::q3_rocket ? "te_rocket_explosion"
               : m.kind == SqShot::q3_plasma ? "te_plasma_explosion"
                                             : "te_bfg_bigexplosion",
               where);
  m.live = false;
}

}  // namespace

SqWornTake sq_arena_take(int item) {
  if (item < 0 || item >= kSqItemCount) return {};
  const std::string_view name = kSqItems[item].classname;
  struct Row {
    std::string_view from, keep;
    SqAmmo ammo;
    int amount;
  };
  static constexpr Row kRows[] = {
      {"weapon_shotgun", "weapon_supershotgun", SqAmmo::shells, 10},
      {"weapon_supershotgun", "weapon_supershotgun", SqAmmo::shells, 10},
      {"weapon_machinegun", "weapon_machinegun", SqAmmo::bullets, 40},
      {"weapon_chaingun", "weapon_chaingun", SqAmmo::cells, 100},
      {"weapon_grenadelauncher", "weapon_grenadelauncher", SqAmmo::grenades, 10},
      {"weapon_rocketlauncher", "weapon_rocketlauncher", SqAmmo::rockets, 10},
      {"weapon_hyperblaster", "weapon_hyperblaster", SqAmmo::cells, 50},
      {"weapon_railgun", "weapon_railgun", SqAmmo::slugs, 10},
      {"weapon_bfg", "weapon_bfg", SqAmmo::cells, 20},
      {"ammo_shells", "", SqAmmo::shells, 10},
      {"ammo_bullets", "", SqAmmo::bullets, 50},
      {"ammo_grenades", "", SqAmmo::grenades, 5},
      {"ammo_rockets", "", SqAmmo::rockets, 5},
      {"ammo_cells", "", SqAmmo::cells, 30},
      {"ammo_slugs", "", SqAmmo::slugs, 10},
  };
  for (const Row& r : kRows)
    if (r.from == name) return {r.keep.empty() ? -1 : sq_item(r.keep), r.ammo, r.amount};
  return {};
}

void sq_arena_body(SqBody& b) {
  b.worn = SqArsenal::arena;
  b.blaster = false;
  for (const SqAmmo a : {SqAmmo::shells, SqAmmo::bullets, SqAmmo::grenades, SqAmmo::rockets,
                         SqAmmo::cells, SqAmmo::slugs})
    b.max_ammo[at(a)] = kMostAmmo;
  b.ammo[at(SqAmmo::bullets)] = kSpawnBullets;
}

int arena_best_weapon(const SqBody& body) {
  for (int w = kSqWeaponCount - 1; w > kSqArenaFirst; w--)
    if (sq_can_fire(body, w)) return w;
  return kSqArenaFirst;
}

bool arena_arms_worn(const Q2Server& s) { return s.cvars.find("sv_wear")->value == "q3"; }

void arena_arms_spawn(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  if (p.body.worn != SqArsenal::arena) return;
  p.hand.weapon = int(SqWeapon::q3_machinegun);
}

void arena_fire(Q2Server& s, int slot, int shots) {
  if (shots <= 0) return;
  const FightHitScope arenas(s, kArenaHits);
  Q2Player& p = s.players[slot];
  const int w = p.hand.weapon;
  const int32_t weapon = arm_of(w);
  const gc::Q3Arm& arm = gc::q3_arm(weapon);
  const SqWeaponRow& r = kSqWeapons[w];
  const sh::Vec3f origin = origin_of(p);
  monster_noise(s, slot);
  p.hostile_until = s.level_time + 1;
  p.pose.shot = true;
  const int quad = fight_multiplier(s, p);
  if (const char* boost = fight_multiplier_sound(quad)) fight_item_sound(s, slot, boost);
  stats_shot(s, slot, w, 1);
  const sh::ViewAxes ax = sh::angle_vectors(p.view_angles);
  const sh::Vec3f muzzle = gc::q3_muzzle(origin, static_cast<int32_t>(p.view_height), ax.forward);
  const int damage = arm.damage * quad;
  const uint32_t me = 1u << slot;
  fight_sound(s, slot + 1, origin, r.sound);
  switch (arm.shot) {
    case gc::Q3Shot::melee: {
      const FightLagScope lag(s, slot);  // the others where he saw them
      const Line l = fight_line(s, muzzle, muzzle + ax.forward * arm.reach, me);
      if (l.player >= 0 || (l.mover >= 0 && monster_index(s, l.mover) >= 0))
        strike(s, slot, l, ax.forward, damage, w, nullptr);
      return;
    }
    case gc::Q3Shot::bullet: {
      gc::Q3Rand rand{draw(s, 2147483647.0)};
      const sh::Vec3f end = gc::q3_bullet_end(muzzle, ax, arm.spread, rand);
      const FightLagScope lag(s, slot);
      strike(s, slot, fight_line(s, muzzle, end, me), ax.forward, damage, w, kBulletMark);
      return;
    }
    case gc::Q3Shot::pellets: {
      const auto ends =
          gc::q3_pellet_ends(muzzle, gc::q3_shot_event_aim(ax.forward), draw(s, 256.0));
      const FightLagScope lag(s, slot);
      for (const sh::Vec3f& end : ends)
        strike(s, slot, fight_line(s, muzzle, end, me), ax.forward, damage, w, kPelletMark);
      return;
    }
    case gc::Q3Shot::beam: {
      const FightLagScope lag(s, slot);
      Line l;
      for (int beam = 0; beam < kBeamsAStep; beam++) {
        if (beam > 0 && !infinite(s)) {  // the hand took the first cell
          if (p.body.ammo[at(r.ammo)] < 1) break;
          p.body.ammo[at(r.ammo)]--;
        }
        l = fight_line(s, muzzle, muzzle + ax.forward * arm.reach, me);
        strike(s, slot, l, ax.forward, damage, w, nullptr);
      }
      fight_line_effect(s, kBeam, muzzle, l.end, slot + 1);
      return;
    }
    case gc::Q3Shot::rail: {
      const FightLagScope lag(s, slot);
      rail(s, slot, muzzle, ax, damage, w);
      return;
    }
    case gc::Q3Shot::missile:
      launch(s, slot, r.shot, weapon, muzzle, ax.forward, quad, w);
      return;
    default:
      return;
  }
}

bool arena_missile(Q2Server& s, Q2Missile& m) {
  if (!sq_arena_shot(m.kind)) return false;
  const FightHitScope arenas(s, kArenaHits);
  const bool grenade = m.kind == SqShot::q3_grenade;
  if (s.level_time + 0.001 >= m.dies_at) {
    burst(s, m, m.origin);
    return true;
  }
  if (m.resting) return true;
  if (grenade) m.velocity.z -= static_cast<float>(s.cvars.find("sv_gravity")->number) * s.step;
  const sh::Vec3f to = m.origin + m.velocity * s.step;
  const uint32_t owner = m.owner >= 0 ? 1u << m.owner : 0u;
  Line l;
  {  // sv_antilag 2 with sv_antilag_projectiles: it meets the players where its owner saw them
    const FightLagScope lag(s, s.lag_missiles ? m.owner : -1);
    l = fight_line(s, m.origin, to, owner);
  }
  if (l.player < 0 && l.fraction >= 1) {
    m.origin = to;
    return true;
  }
  if (l.player < 0 && l.sky) {
    m.live = false;
    return true;
  }
  const sh::Vec3f dir = unit(m.velocity);
  const bool body = l.player >= 0 || (l.mover >= 0 && monster_index(s, l.mover) >= 0);
  if (grenade && !body) {  // off anything that is no body, keeping part of its speed
    m.origin = l.end + l.normal;
    m.velocity = (m.velocity - l.normal * (2 * sh::dot(m.velocity, l.normal))) * gc::kQ3BounceKeep;
    if (l.normal.z > gc::kQ3BounceRestSlope && sh::length(m.velocity) < gc::kQ3BounceRestSpeed) {
      m.velocity = {};
      m.resting = true;
    } else {
      fight_sound(s, fight_missile_entity(s, m), m.origin, kArenaArmSounds[0]);
    }
    return true;
  }
  if (l.player >= 0)
    fight_hurt(s, l.player, m.owner, dir, m.damage, m.damage, m.weapon);
  else if (l.mover >= 0)
    map_damage(s, l.mover, m.owner, m.damage, dir, false, &l.end);
  burst(s, m, l.end, l.player, l.player >= 0 ? -1 : l.mover);
  return true;
}

SqQuakeWords sq_arena_words(int w, bool blast) {
  if (!sq_arena_weapon(w)) return {};
  const gc::Q3ArmWords words = gc::q3_arm_words(w - kSqArenaFirst + gc::kQ3Gauntlet, blast);
  return {words.words, words.tail};
}

#else  // SE_BUILT_Q3

// A build without Quake III Arena: its weapons are never worn (`sv_wear q3` is not offered), and
// every call does nothing.
SqWornTake sq_arena_take(int) { return {}; }
void sq_arena_body(SqBody&) {}
int arena_best_weapon(const SqBody&) { return 0; }
bool arena_arms_worn(const Q2Server&) { return false; }
void arena_arms_spawn(Q2Server&, int) {}
void arena_fire(Q2Server&, int, int) {}
bool arena_missile(Q2Server&, Q2Missile&) { return false; }
SqQuakeWords sq_arena_words(int, bool) { return {}; }

#endif  // SE_BUILT_Q3

}  // namespace shooters_edge::server
