// Quake's weapons in Quake II's rules (q2_quake_arms.hpp).
//
// ge:summary Quake's eight weapons fired whole by Quake II's rules: kit, items, shots, missiles
// ge:keywords q1-arms quake-weapons remix-weapons quake_fire quake_missile sq_quake_take
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q1_arms_test.cpp
#include "shooters_edge/games/q2/server/q2_quake_arms.hpp"

#include <string_view>

#include "core/prng.hpp"
#include "shooters_edge/classic/axe_swing.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_stats.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#include "shooters_edge/games/q1/defs/q1_shots.hpp"
#endif

namespace shooters_edge::server {

#if SE_BUILT_Q1

namespace gc = ge::classic;

namespace {

int at(SqAmmo a) { return static_cast<int>(a); }

sh::Vec3f origin_of(const Q2Player& p) {
  return {float(p.move.origin[0]) * 0.125f, float(p.move.origin[1]) * 0.125f,
          float(p.move.origin[2]) * 0.125f};
}

gc::Q1ArmId arm_of(int w) { return static_cast<gc::Q1ArmId>(w - kSqQuakeFirst); }

sh::Vec3f unit(sh::Vec3f v) {
  const float n = sh::length(v);
  return n > 0 ? v * (1 / n) : v;
}

// The hit set Quake's weapons bring here: their lines meet a player by Quake's own rules.
const sh::HitRules& kQuakeHits = *profiles::remix_hits("q2", "q1");

constexpr int32_t kSolid = 1;  // the contents bit of a wall

bool infinite(const Q2Server& s) { return fight_anyflag(s, 8192) || fight_midair(s); }

// A blow from `slot`'s weapon `w` on what line `l` met: a player, a monster or a shootable map
// entity; `blood` drawn where it bleeds, `wall` where it does not. True when it met a body.
bool strike(Q2Server& s, int slot, const Line& l, sh::Vec3f dir, int damage, int w,
            const char* wall) {
  if (l.player >= 0) {
    fight_hurt(s, l.player, slot, dir, damage, damage, w);
    fight_effect(s, gc::kQ1HitBlood, l.end, l.normal);
    return true;
  }
  if (l.fraction >= 1 || l.sky) return false;
  const bool body = l.mover >= 0 && monster_index(s, l.mover) >= 0;
  if (l.mover >= 0) map_damage(s, l.mover, slot, damage, dir, false, &l.end);
  if (body) {
    fight_effect(s, gc::kQ1HitBlood, l.end, l.normal);
    return true;
  }
  if (wall != nullptr) fight_effect(s, wall, l.end, l.normal);
  monster_noise(s, slot, l.end, true);
  return false;
}

// These rules' world as a host of Quake's shots (games/q1/defs/q1_shots.hpp): `slot`'s weapon `w`,
// each blow `quad` times as strong.
struct Shots {
  Q2Server& s;
  int slot, w, quad;

  Line line(sh::Vec3f from, sh::Vec3f to) { return fight_line(s, from, to, 1u << slot); }
  static bool clear(const Line& l) { return l.player < 0 && (l.fraction >= 1 || l.sky); }
  // A player's slot, or a monster's or a shootable entity's number past the slots.
  int body(const Line& l) const {
    if (l.player >= 0) return l.player;
    if (l.mover < 0) return -1;
    const bool harmed =
        monster_index(s, l.mover) >= 0 || s.entities[static_cast<size_t>(l.mover)].health > 0;
    return harmed ? sh::kMaxClients + l.mover : -1;
  }
  float crandom() { return fight_crandom(s); }
  void hole(const Line& l) {
    fight_effect(s, gc::kQ1HitPellet, l.end, l.normal);
    monster_noise(s, slot, l.end, true);  // what a monster with no enemy may hear
  }
  void pellet(const Line& l, bool harmed) {
    if (harmed)
      fight_effect(s, gc::kQ1HitBlood, l.end, l.normal);
    else
      hole(l);
  }
  void blow(int /*body*/, const Line& l, sh::Vec3f dir, float points) {
    const int damage = static_cast<int>(points) * quad;
    if (l.player >= 0)
      fight_hurt(s, l.player, slot, dir, damage, damage, w);
    else
      map_damage(s, l.mover, slot, damage, dir, false, &l.end);
  }
  void strike(gc::Q1Strike, const Line& l, int body, sh::Vec3f dir, float points) {
    blow(body, l, dir, points);
    pellet(l, true);
  }
  void rings(const Line& l) {
    fight_sound(s, slot + 1, l.end, profiles::kQ1Weapons[0].land_sound.data());
    hole(l);
  }
  sh::Vec3f wall(sh::Vec3f from, sh::Vec3f to) const {
    return map_trace(s, from, {}, {}, to, kSolid).end;
  }
  void beam(sh::Vec3f from, sh::Vec3f to) { fight_line_effect(s, gc::kQ1Beam, from, to, slot + 1); }
};

gc::ShotAxes<sh::Vec3f> aim_of(const Q2Player& p) {
  const sh::ViewAxes ax = sh::angle_vectors(p.view_angles);
  return {ax.forward, ax.right, ax.up};
}

Q2Missile* missile(Q2Server& s, int slot, SqShot kind, sh::Vec3f start, sh::Vec3f velocity,
                   float life, int w) {
  Q2Missile* m = fight_new_missile(s);
  if (m == nullptr) return nullptr;
  *m = Q2Missile{};
  m->live = true;
  m->kind = kind;
  m->owner = slot;
  m->weapon = w;
  m->origin = start;
  m->velocity = velocity;
  m->dies_at = s.level_time + life;
  m->fired_z = origin_of(s.players[slot]).z;
  return m;
}

// The lightning gun under water: every cell let go at once round the firer.
void discharge(Q2Server& s, int slot, int w) {
  Q2Player& p = s.players[slot];
  int& cells = p.body.ammo[at(SqAmmo::cells)];
  const int points = static_cast<int>(gc::kQ1DischargePerCell) * (cells + 1);  // this shot's too
  cells = 0;
  fight_blast(s, origin_of(p), slot, points, float(points + 40), w);
  p.hand.pending = sq_best_weapon(p.body);
}

// A blast where missile `m` is: its radius damage to all near (`ignore` and `ignore_entity` left
// out), Quake's explosion and its sound, the missile gone.
void burst(Q2Server& s, Q2Missile& m, sh::Vec3f where, int ignore = -1, int ignore_entity = -1) {
  fight_blast(s, where, m.owner, m.radius_damage, m.radius, m.weapon, ignore, false, ignore_entity);
  fight_effect(s, gc::kQ1Blast, where);
  fight_sound(s, fight_missile_entity(s, m), where, gc::kQ1Blasted);
  m.live = false;
}

}  // namespace

SqQuakeTake sq_quake_take(int item) {
  if (item < 0 || item >= kSqItemCount) return {};
  const std::string_view name = kSqItems[item].classname;
  struct Row {
    std::string_view from, keep;
    SqAmmo ammo;
    int amount;
  };
  static constexpr Row kRows[] = {
      {"weapon_shotgun", "weapon_supershotgun", SqAmmo::shells, 5},
      {"weapon_supershotgun", "weapon_supershotgun", SqAmmo::shells, 5},
      {"weapon_machinegun", "weapon_machinegun", SqAmmo::bullets, 30},
      {"weapon_chaingun", "weapon_chaingun", SqAmmo::bullets, 30},
      {"weapon_grenadelauncher", "weapon_grenadelauncher", SqAmmo::rockets, 5},
      {"weapon_rocketlauncher", "weapon_rocketlauncher", SqAmmo::rockets, 5},
      {"weapon_hyperblaster", "weapon_railgun", SqAmmo::cells, 15},
      {"weapon_railgun", "weapon_railgun", SqAmmo::cells, 15},
      {"weapon_bfg", "weapon_railgun", SqAmmo::cells, 15},
      {"ammo_shells", "", SqAmmo::shells, 20},
      {"ammo_bullets", "", SqAmmo::bullets, 25},
      {"ammo_grenades", "", SqAmmo::rockets, 5},
      {"ammo_rockets", "", SqAmmo::rockets, 5},
      {"ammo_cells", "", SqAmmo::cells, 6},
      {"ammo_slugs", "", SqAmmo::cells, 6},
  };
  for (const Row& r : kRows)
    if (r.from == name) return {r.keep.empty() ? -1 : sq_item(r.keep), r.ammo, r.amount};
  return {};
}

void sq_quake_body(SqBody& b) {
  b.worn = SqArsenal::quake;
  b.blaster = false;
  b.max_ammo[at(SqAmmo::shells)] = 100;
  b.max_ammo[at(SqAmmo::bullets)] = 200;
  b.max_ammo[at(SqAmmo::rockets)] = 100;
  b.max_ammo[at(SqAmmo::cells)] = 100;
  b.max_ammo[at(SqAmmo::grenades)] = 0;
  b.max_ammo[at(SqAmmo::slugs)] = 0;
  b.ammo[at(SqAmmo::shells)] = 25;
}

bool quake_arms_worn(const Q2Server& s) { return s.cvars.find("sv_wear")->value == "q1"; }

void quake_arms_spawn(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  p.q1_cut_at = 0;
  p.q1_nail_left = false;
  p.q1_beam_next = 0;
  p.q1_beam_held = false;
  p.q1_run_from = p.q1_last_shot = -100;
  if (p.body.worn != SqArsenal::quake) return;
  p.hand.weapon = int(SqWeapon::q1_shotgun);
}

void quake_fire(Q2Server& s, int slot, int shots) {
  if (shots <= 0) return;
  const FightHitScope quakes(s, kQuakeHits);
  Q2Player& p = s.players[slot];
  const int w = p.hand.weapon;
  const gc::Q1ArmId id = arm_of(w);
  const SqWeaponRow& r = kSqWeapons[w];
  const sh::Vec3f origin = origin_of(p);
  monster_noise(s, slot);
  p.hostile_until = s.level_time + 1;
  p.pose.shot = true;
  // The view model's fire run: from this shot, or on round while a held weapon keeps firing.
  if (!gc::kQ1ArmFrames[int(id)].loops || s.frame_number - p.q1_last_shot > 1)
    p.q1_run_from = s.frame_number;
  p.q1_last_shot = s.frame_number;
  const int quad = fight_multiplier(s, p);
  if (const char* boost = fight_multiplier_sound(quad)) fight_item_sound(s, slot, boost);
  stats_shot(s, slot, w, 1);
  const gc::ShotAxes<sh::Vec3f> ax = aim_of(p);
  Shots shot{s, slot, w, quad};
  // The second shell or nail the super weapons' shot takes beside the one the hand took.
  const auto second = [&](SqAmmo a) {
    if (infinite(s)) return true;
    if (p.body.ammo[at(a)] < 1) return false;
    p.body.ammo[at(a)]--;
    return true;
  };
  const auto heard = [&](const char* sample) { fight_sound(s, slot + 1, origin, sample); };
  switch (id) {
    case gc::Q1ArmId::axe:
      heard(r.sound);
      p.q1_cut_at = s.level_time + gc::kQ1AxeDelay;
      return;
    case gc::Q1ArmId::shotgun:
    case gc::Q1ArmId::super_shotgun: {  // on a single shell, the shotgun's blast
      const bool both = id == gc::Q1ArmId::super_shotgun && second(SqAmmo::shells);
      heard(both ? r.sound : kSqWeapons[int(SqWeapon::q1_shotgun)].sound);
      const FightLagScope lag(s, slot);  // the others where he saw them
      gc::q1_pellets(shot, origin, ax, both);
      return;
    }
    case gc::Q1ArmId::nailgun:
    case gc::Q1ArmId::super_nailgun: {
      const bool heavy = id == gc::Q1ArmId::super_nailgun && second(SqAmmo::bullets);
      heard(heavy ? r.sound : kSqWeapons[int(SqWeapon::q1_nailgun)].sound);
      const sh::Vec3f start = gc::q1_nail_from(origin, ax, heavy, p.q1_nail_left);
      if (!heavy) p.q1_nail_left = !p.q1_nail_left;
      Q2Missile* m = missile(s, slot, heavy ? SqShot::q1_super_spike : SqShot::q1_spike, start,
                             ax.forward * gc::kQ1SpikeSpeed, gc::kQ1SpikeLife, w);
      if (m != nullptr)
        m->damage = static_cast<int>(heavy ? gc::kQ1SuperSpikeDamage : gc::kQ1SpikeDamage) * quad;
      return;
    }
    case gc::Q1ArmId::grenade_launcher: {
      heard(r.sound);
      const sh::Vec3f v = gc::q1_grenade_throw(shot, ax, p.view_angles.x == 0);
      Q2Missile* m = missile(s, slot, SqShot::q1_grenade, origin, v, gc::kQ1GrenadeFuse, w);
      if (m != nullptr) {
        m->radius_damage = static_cast<int>(gc::kQ1GrenadeSplash) * quad;
        m->radius = float(m->radius_damage + 40);
      }
      return;
    }
    case gc::Q1ArmId::rocket_launcher: {
      heard(r.sound);
      const sh::Vec3f start = gc::q1_rocket_from(origin, ax);
      Q2Missile* m = missile(s, slot, SqShot::q1_rocket, start, ax.forward * gc::kQ1RocketSpeed,
                             gc::kQ1RocketLife, w);
      if (m != nullptr) {
        const auto draw = static_cast<float>(ge::core::next(s.rng));
        m->damage = static_cast<int>(gc::q1_rocket_hit(draw)) * quad;
        m->radius_damage = static_cast<int>(gc::kQ1RocketSplash) * quad;
        m->radius = float(m->radius_damage + 40);
      }
      return;
    }
    case gc::Q1ArmId::lightning:
      if (!p.q1_beam_held) {
        fight_sound(s, slot + 1, origin, gc::kQ1BeamStart);
        p.q1_beam_held = true;
      }
      if (p.water_level > 1) {
        discharge(s, slot, w);
        return;
      }
      if (s.level_time >= p.q1_beam_next - 0.001) {
        heard(gc::kQ1BeamHit);
        p.q1_beam_next = s.level_time + gc::kQ1BeamSoundEvery;
      }
      {
        const FightLagScope lag(s, slot);  // the others where he saw them
        gc::q1_lightning(shot, origin, ax);
      }
      return;
  }
}

void quake_arms_frame(Q2Server& s, int slot, bool attack) {
  Q2Player& p = s.players[slot];
  if (!attack) p.q1_beam_held = false;
  if (p.q1_cut_at <= 0 || s.level_time + 0.001 < p.q1_cut_at) return;
  p.q1_cut_at = 0;
  if (!p.alive) return;
  const FightHitScope quakes(s, kQuakeHits);
  // The axe's cut lands, along the view as it is now.
  const FightLagScope lag(s, slot);  // the others where he saw them
  Shots cut{s, slot, int(SqWeapon::q1_axe), fight_multiplier(s, p)};
  gc::q1_axe(cut, origin_of(p), aim_of(p));
}

bool quake_missile(Q2Server& s, Q2Missile& m) {
  if (!sq_quake_shot(m.kind)) return false;
  const FightHitScope quakes(s, kQuakeHits);
  const bool grenade = m.kind == SqShot::q1_grenade;
  if (s.level_time + 0.001 >= m.dies_at) {
    if (grenade)
      burst(s, m, m.origin);
    else
      m.live = false;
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
  const bool met = l.player >= 0 || l.fraction < 1;
  if (!met) {
    m.origin = to;
    return true;
  }
  if (l.player < 0 && l.sky) {
    m.live = false;
    return true;
  }
  const sh::Vec3f dir = unit(m.velocity);
  const bool body = l.player >= 0 || (l.mover >= 0 && monster_index(s, l.mover) >= 0);
  switch (m.kind) {
    case SqShot::q1_spike:
    case SqShot::q1_super_spike:
      strike(s, m.owner, l, dir, m.damage, m.weapon,
             m.kind == SqShot::q1_spike ? gc::kQ1HitSpike : gc::kQ1HitSuperSpike);
      m.live = false;
      return true;
    case SqShot::q1_rocket: {
      if (l.player >= 0)
        fight_hurt(s, l.player, m.owner, dir, m.damage, m.damage, m.weapon);
      else if (l.mover >= 0)
        map_damage(s, l.mover, m.owner, m.damage, dir, false, &l.end);
      burst(s, m, l.end - dir * 8, l.player, l.player >= 0 ? -1 : l.mover);
      return true;
    }
    default:  // the grenade: it bursts on a body it touches, and bounces off anything else
      if (body) {
        burst(s, m, l.end);
        return true;
      }
      m.origin = l.end + l.normal * 0.1f;
      m.velocity = m.velocity - l.normal * (1.5f * sh::dot(m.velocity, l.normal));
      if (l.normal.z > 0.7f && sh::length(m.velocity) < 60) {
        m.velocity = {};
        m.resting = true;
      } else {
        fight_sound(s, fight_missile_entity(s, m), m.origin, gc::kQ1Bounce);
      }
      return true;
  }
}

int quake_view_frame(const Q2Server& s, const Q2Player& p) {
  const int w = p.hand.weapon;
  if (!sq_quake_weapon(w)) return p.hand.frame;
  const gc::Q1ArmId id = arm_of(w);
  if (gc::kQ1ArmFrames[int(id)].loops && s.frame_number - p.q1_last_shot > 1) return 0;
  const float swung = static_cast<float>(p.q1_run_from) * 0.1f;  // s
  return gc::q1_view_frame(id, static_cast<int>(s.frame_number - p.q1_run_from),
                           gc::q1_axe_swing(swung));
}

SqQuakeWords sq_quake_words(int w) {
  switch (static_cast<SqWeapon>(w)) {
    case SqWeapon::q1_axe:
      return {"was ax-murdered by"};
    case SqWeapon::q1_shotgun:
      return {"chewed on", "'s boomstick"};
    case SqWeapon::q1_super_shotgun:
      return {"ate 2 loads of", "'s buckshot"};
    case SqWeapon::q1_nailgun:
      return {"was nailed by"};
    case SqWeapon::q1_super_nailgun:
      return {"was punctured by"};
    case SqWeapon::q1_grenade_launcher:
      return {"eats", "'s pineapple"};
    case SqWeapon::q1_rocket_launcher:
      return {"rides", "'s rocket"};
    case SqWeapon::q1_lightning:
      return {"accepts", "'s shaft"};
    default:
      return {};
  }
}

#else  // SE_BUILT_Q1

// A build without Quake: its weapons are never worn (`sv_wear q1` is not offered), and every call
// does nothing (the view's frame is the hand's own).
SqQuakeTake sq_quake_take(int) { return {}; }
void sq_quake_body(SqBody&) {}
bool quake_arms_worn(const Q2Server&) { return false; }
void quake_arms_spawn(Q2Server&, int) {}
void quake_fire(Q2Server&, int, int) {}
void quake_arms_frame(Q2Server&, int, bool) {}
bool quake_missile(Q2Server&, Q2Missile&) { return false; }
int quake_view_frame(const Q2Server&, const Q2Player& p) { return p.hand.frame; }
SqQuakeWords sq_quake_words(int) { return {}; }

#endif  // SE_BUILT_Q1

}  // namespace shooters_edge::server
