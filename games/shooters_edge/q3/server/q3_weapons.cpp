// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S WEAPONS FIRED. What a weapon IS (its row, its spread,
// its missile's numbers, the muzzle) is shooters_edge/q3/defs/q3_arms.hpp's, shared with a client's
// prediction and with other games' rules that wear these weapons; this file is what a shot does in
// a match.
//
// - **A shot** (`Shot`): who fires, the view's axes, the muzzle and the damage power's
//   multiplier, taken once. Every hit of the shot pushes along the same forward vector, which
//   the damage makes unit length in place.
// - **The lines.** The gauntlet reaches a body or nothing. A bullet's end is thrown by the
//   game's random numbers, and its end is told as flesh or as a wall. The shotgun's blast is one
//   event carrying a seed; its eleven pellets are the lines every client draws from that seed,
//   and the blast counts as one hit at most. The lightning hurts what its line ends on. The rail
//   goes through up to four bodies (each taken out of the space until the line is done) and
//   every second hit in a row is rewarded.
// - **A missile** is launched as its row says; its flight to its end is q3_missile_flight.cpp's.
// - **Team Arena's sphere**: a line that meets it glances off and goes on from there
//   (q3_team_arena_sphere.cpp).
// - **Lag compensation** (sv_antilag, off unless set): while a shot is fired its lines meet the
//   others where the shooter's screen showed them (q3_antilag.hpp).
// - **Accuracy**: a shot counts once when fired (not the gauntlet's, nor the hook's) and a hit
//   once when it hurts a living player of another side.
//
// ge:summary Quake III Arena's weapons fired in a match: lines, pellets, rails, missiles launched
// ge:keywords q3 q3-weapons fire-weapon gauntlet bullet shotgun pellets railgun impressive
// ge:keywords lightning missile launch grapple hook sphere-glance
// ge:keywords accuracy-hit quad muzzle rail-trail
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>

#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_arms.hpp"
#endif
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_shots.hpp"
#include "shooters_edge/q3/server/q3_antilag.hpp"
#include "shooters_edge/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_shot_internal.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::server {

using namespace detail::q3_shot;

namespace detail::q3_shot {

Shot take_aim(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  const sh::ViewAxes aim = gc::q3_view_axes(c.ps.view_angles);
  const sh::Vec3f muzzle = gc::q3_muzzle(gc::q3_vec(e.s.pos.base), c.ps.view_height, aim.forward);
  const bool quad = c.ps.powerups[gc::kQ3PowerQuad] != 0;
  const bool doubler =
      gc::q3_persistent_of(c.ps.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerDoubler;
  const float harm = (quad ? g.set.quad_factor : 1) * (doubler ? 2.0f : 1.0f);
  return {g, e, c, aim, muzzle, quad, harm};
}

void reward_rail(Shot& shot, int hits) {
  int32_t& run = shot.c.accurate_count;
  if (!hits) {
    run = 0;
    return;
  }
  ++shot.c.accuracy_hits;
  run += hits;
  if (run < 2) return;
  run -= 2;
  q3_award(shot.g, shot.c, gc::kQ3EfAwardImpressive, gc::kQ3PersImpressive);
}

gc::Q3Trajectory flight(const Shot& shot, sh::Vec3f from, sh::Vec3f rate, bool falls) {
  gc::Q3Trajectory path{};
  path.kind = falls ? gc::kQ3TrGravity : gc::kQ3TrLinear;
  path.time = shot.g.level.time;
  gc::q3_put(path.base, from);
  gc::q3_put(path.delta, gc::q3_whole(rate));
  return path;
}

Q3Ent& launch_worn(Shot& shot, int32_t look, const gc::Q3Trajectory& path, gc::Q3Missile row) {
  const gc::Q3Missile own = gc::q3_missile(look);
  const int32_t held = shot.by.s.weapon;
  row.means = look == held ? own.means : gc::q3_arm(held).means;
  row.blast_means = own.blast_means;
  row.damage = shot.hurts(row.damage);
  row.blast = shot.hurts(row.blast);
  Q3Ent& m = q3_launch_on(shot.g, shot.by, look, path, row);
  m.hits = shot.hits;
  return m;
}

void worn_discharge(Shot& shot, const profiles::WeaponRow& row, int32_t weapon) {
  int32_t& cells = shot.c.ps.ammo[weapon];
  const int32_t let_go = cells + shot.c.worn_spent;
  cells = 0;
  q3_radius_damage(shot.g, {.origin = gc::q3_vec(shot.by.s.pos.base),
                            .damage = static_cast<float>(shot.hurts(
                                static_cast<int32_t>(row.splash * static_cast<float>(let_go)))),
                            .attacker = shot.me(),
                            .means = gc::q3_arm(weapon).means,
                            .hits = shot.hits});
}

}  // namespace detail::q3_shot

namespace {

constexpr float kGlanceReach = 8192;  // how far a line goes on off a sphere
constexpr float kPlayerTop = 32;      // a standing player's box over his place
constexpr std::string_view kMissileNames[gc::kQ3TeamArenaWeaponCount] = {
    "", "", "", "", "grenade", "rocket", "", "", "plasma", "bfg", "hook", "nail", "prox mine", ""};

sh::Vec3f middle_of(const Q3Ent& e) { return e.r.origin + (e.r.mins + e.r.maxs) * 0.5f; }

// An event of its own where a line ended, facing off what it hit.
Q3Ent& mark(Q3Game& g, const gc::Q3Trace& hit, int32_t event) {
  Q3Ent& told = q3_temp_entity(g, hit.end, event);
  told.s.event_parm = q3_dir_byte(hit.normal);
  return told;
}

// The same on a player: his client bleeds by the weapon that did it.
void mark_flesh(Shot& shot, const gc::Q3Trace& hit, const Q3Ent& target) {
  Q3Ent& told = mark(shot.g, hit, gc::kQ3EvMissileHit);
  told.s.weapon = shot.by.s.weapon;
  told.s.other_entity = target.s.number;
}

// The slot a worn weapon's round came from, for the windows to know the weapon by; 0 for the game's
// own, whose bullets are all alike.
int32_t worn_slot(const Shot& shot) {
  const Q3Wear* wear = shot.g.set.wear;
  const int32_t w = shot.by.s.weapon;
  if (wear == nullptr || w <= gc::kQ3WeaponNone || w >= gc::kQ3WeaponCount) return 0;
  return wear->arm[static_cast<size_t>(w)] != nullptr ? w : 0;
}

// A bullet's mark where it struck (or glanced), its end snapped toward where it came from; a
// player struck counts as a hit.
Q3Ent& bullet_mark(Shot& shot, gc::Q3Trace& hit, sh::Vec3f from) {
  Q3Ent& target = shot.g.ents[hit.entity];
  hit.end = gc::q3_snap_towards(hit.end, from);
  const bool flesh = is_flesh(target);
  Q3Ent& told =
      q3_temp_entity(shot.g, hit.end, flesh ? gc::kQ3EvBulletHitFlesh : gc::kQ3EvBulletHitWall);
  told.s.other_entity = shot.me();
  told.s.event_parm = flesh ? target.s.number : q3_dir_byte(hit.normal);
  told.s.weapon = worn_slot(shot);
  if (target.take_damage) shot.count_hit(target);
  return target;
}

// These rules' world as a host of their own shots (q3/defs/q3_shots.hpp): `shot` of `arm`. A line
// glances off Team Arena's spheres on its way, and each of its stretches is told.
struct Lines {
  Shot& shot;
  const gc::Q3Arm& arm;
  bool counted = false;  // a shotgun's one hit, told to the scores once
  int hits = 0;          // the bodies a rail struck that count
  int through_count = 0;
  int32_t passed[gc::kQ3RailMaxHits] = {};  // those it went through, out of the space until it ends
  int32_t pass = shot.me();                 // whom a line leaves out

  using Met = Q3ShotPath;
  Met line(sh::Vec3f from, sh::Vec3f to) {
    if (arm.shot == gc::Q3Shot::melee || arm.shot == gc::Q3Shot::rail)
      return {.hit = q3_shot_trace(shot.g, *shot.hits, from, to, pass), .from = from};
    const float far = arm.shot == gc::Q3Shot::beam ? arm.reach : kGlanceReach;
    Met path = q3_shot_path(shot.g, *shot.hits, from, to, shot.me(), far);
    if (arm.shot == gc::Q3Shot::bullet)
      for (int32_t n = 0; n < path.glances; ++n) {
        Q3ShotStretch& glanced = path.glanced[static_cast<size_t>(n)];
        bullet_mark(shot, glanced.hit, glanced.from);
      }
    return path;
  }
  bool clear(const Met& m) const {
    return !m.struck || m.hit.entity == gc::kQ3EntityNone || !takes_mark(m.hit);
  }
  bool harms(const Met& m) const { return shot.g.ents[m.hit.entity].take_damage; }
  sh::Vec3f bullet_end(float spread) const {
    return gc::q3_bullet_end(shot.muzzle, shot.aim, spread, shot.g.rand);
  }
  int32_t seed() const { return shot.g.rand.next() & 255; }
  void blast(int32_t seed, sh::Vec3f aim) const {
    Q3Ent& told = q3_temp_entity(shot.g, shot.muzzle, gc::kQ3EvShotgun);
    told.s.other_entity = shot.me();
    told.s.event_parm = seed;
    gc::q3_put(told.s.origin2, aim);
  }
  // A pellet that hurts counts when the one it hurt still lives: the first that does is the shot's
  // one hit, counted there and then (a later pellet's kill tells the scores with it).
  void pellet(const Met& m, float points) {
    Q3Ent& target = shot.g.ents[m.hit.entity];
    blow(target, m.hit.end, points);
    if (counted || !q3_counts_as_hit(shot.g, target, shot.me())) return;
    counted = true;
    ++shot.c.accuracy_hits;
  }
  static void pellets_land() {}
  void strike(Met m, float points) {
    Q3Ent& target = shot.g.ents[m.hit.entity];
    switch (arm.shot) {
      case gc::Q3Shot::bullet:
        bullet_mark(shot, m.hit, m.from);  // its end snapped, and the hit counted
        return blow(target, m.hit.end, points);
      case gc::Q3Shot::melee:
        if (target.is_client) mark_flesh(shot, m.hit, target);
        if (shot.quad) q3_add_event(shot.g, shot.by, gc::kQ3EvPowerupQuad, 0);
        return blow(target, m.hit.end, points);
      default:
        blow(target, m.hit.end, points);
        if (!is_flesh(target)) return mark_missed(m);
        mark_flesh(shot, m.hit, target);
        shot.count_hit(target);
    }
  }
  void wall(Met m) const {  // a pellet's is drawn from the pattern
    if (arm.shot == gc::Q3Shot::bullet) bullet_mark(shot, m.hit, m.from);
    if (arm.shot == gc::Q3Shot::beam) mark_missed(m);
  }
  // Each stretch after a glance is a bolt of its own (the first the client draws itself).
  void bolt(sh::Vec3f, sh::Vec3f, const Met& path) const {
    const auto told = [this](sh::Vec3f from, sh::Vec3f to) {
      Q3Ent& e = q3_temp_entity(shot.g, from, gc::kQ3EvLightningBolt);
      gc::q3_put(e.s.origin2, gc::q3_whole(to));
    };
    for (int32_t n = 1; n < path.glances; ++n) {
      const Q3ShotStretch& glanced = path.glanced[static_cast<size_t>(n)];
      told(glanced.from, glanced.hit.end);
    }
    if (path.glances > 0) told(path.from, path.hit.end);
  }
  bool through(const Met& m, float points, gc::Q3RailLine& rail) {
    if (m.hit.entity >= gc::kQ3EntityWorld) return false;
    Q3Ent& target = shot.g.ents[m.hit.entity];
    sh::Vec3f along = rail.to - rail.from, met, off;
    sh::normalize(along);
    const Q3Glance glance = target.take_damage
                                ? q3_sphere_glance(shot.g, target, along, m.hit.end, met, off)
                                : Q3Glance::passes;
    if (glance == Q3Glance::bounces) {  // a trail to the sphere, then on from where it met it
      trail(rail.drawn_from, m.hit, kNoMark);
      rail.to = q3_glance_end(rail.from, met, off, arm.reach);
      rail.from = rail.drawn_from = met;
      pass = gc::kQ3EntityNone;  // the one who fired may be hit by it
    } else if (glance == Q3Glance::strikes) {
      hits += q3_counts_as_hit(shot.g, target, shot.me());
      blow(target, m.hit.end, points);
    }
    if (m.hit.contents & gc::kQ3Solid) return false;
    passed[through_count++] = m.hit.entity;
    q3_unlink(shot.g.space, target);
    return true;
  }
  void rail_end(const gc::Q3RailLine& rail, const Met& m) {
    for (const int32_t n : std::span(passed).first(static_cast<size_t>(through_count)))
      q3_link(shot.g.space, shot.g.ents[n]);
    trail(rail.drawn_from, m.hit, takes_mark(m.hit) ? q3_dir_byte(m.hit.normal) : kNoMark);
    reward_rail(shot, hits);
  }

  void blow(Q3Ent& target, const sh::Vec3f& at, float points) const {
    shot.hurt(target, at, shot.hurts(static_cast<int32_t>(points)), arm.means);
  }
  void mark_missed(const Met& m) const { mark(shot.g, m.hit, gc::kQ3EvMissileMiss); }
  // A trail from `start` (nearer the drawn gun) to where the line ended, whose colours it wears.
  void trail(sh::Vec3f start, const gc::Q3Trace& end, int32_t parm) const {
    Q3Ent& told = q3_temp_entity(shot.g, gc::q3_snap_towards(end.end, start), gc::kQ3EvRailTrail);
    told.s.event_parm = parm;
    told.s.client = shot.by.s.client;
    gc::q3_put(told.s.origin2, gc::q3_trail_start(start, shot.aim));
  }
};

// One shot of `arm` along the aim; false when it made none.
bool shoot(Shot& shot, const gc::Q3Arm& arm) {
  const bool team_match = shot.g.set.game_type == gc::kQ3GameTeam;
  Lines lines{shot, arm};
  return gc::q3_shoot(lines, arm, shot.muzzle, shot.aim,
                      static_cast<float>(team_match ? arm.damage_team : arm.damage));
}

// A missile of `weapon` on `path`, `owner`'s, by the numbers of `row`.
Q3Ent& launch(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path,
              const gc::Q3Missile& row) {
  const bool hook = weapon == gc::kQ3GrapplingHook;
  Q3Ent& m = q3_spawn(g);
  m.class_name = kMissileNames[weapon];
  m.clip_mask = gc::kQ3MaskShot;
  m.parent = m.r.owner = owner.s.number;
  m.r.origin = gc::q3_vec(path.base);
  m.r.sv_flags = kQ3SvUseCurrentOrigin;
  m.think = hook ? Q3Think::weapon_hook : Q3Think::missile_explode;
  m.next_think = g.level.time + row.life_ms;
  m.means = row.means;
  if (!hook) {
    m.damage = row.damage;
    m.splash_damage = row.blast;
    m.splash_radius = row.radius;
    m.splash_means = row.blast_means;
  }
  gc::Q3EntityState& s = m.s;
  s.pos = path;
  s.weapon = weapon;
  s.type = gc::kQ3KindMissile;
  if (row.bounces) s.flags = gc::kQ3EfBounceHalf;
  return m;
}

Q3Ent& launch(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path) {
  return launch(g, owner, weapon, path, gc::q3_missile(weapon));
}

void fire_missile(Shot& shot, int32_t weapon) {
  const gc::Q3Trajectory path =
      gc::q3_launch(weapon, shot.muzzle, shot.aim.forward, shot.g.level.time);
  Q3Ent& m = launch(shot.g, shot.by, weapon, path);
  for (int32_t* harm : {&m.damage, &m.splash_damage}) *harm = shot.hurts(*harm);
}

// The hook is thrown once a press, and only while none is out.
void fire_hook(Shot& shot) {
  Q3Client& c = shot.c;
  if (!std::exchange(c.fire_held, true) && c.hook < 0) {
    const int32_t weapon = gc::kQ3GrapplingHook;
    Q3Ent& hook = launch(shot.g, shot.by, weapon,
                         gc::q3_throw(weapon, shot.muzzle, shot.aim.forward, shot.g.level.time));
    hook.s.other_entity = shot.me();  // whose beam a client draws to it
    c.hook = hook.s.number;
  }
}

// ANOTHER GAME'S WEAPONS (q3_worn_arms.hpp): a slot's row fired by its kind, its lines and
// blasts by the set the weapons bring (`shot.hits`).

// A cut along the aim: what stands within `reach` takes the row's damage.
void worn_cut(Shot& shot, const profiles::WeaponRow& row, int32_t means) {
  const gc::Q3Trace hit = shot.reach(row.reach);
  if (hit.entity >= gc::kQ3EntityWorld || !takes_mark(hit)) return;
  Q3Ent& target = shot.g.ents[hit.entity];
  if (!target.take_damage) return;
  if (is_flesh(target)) mark_flesh(shot, hit, target);
  shot.hurt(target, hit.end, shot.hurts(static_cast<int32_t>(row.damage)), means);
}

// Lines thrown round an aim by the game's random numbers, two draws each: `across` and `up` are
// shares of the forward line. `one_blow`: a player's pellets land as one blow (else each is its
// own, pushing by `knock`); a wall is marked where each lands.
struct Spray {
  int count = 1;
  float across = 0, up = 0;
  float reach = 0;
  int32_t each = 0;
  int32_t knock = -1;
  bool one_blow = true;
};
void worn_pellets(Shot& shot, const sh::ViewAxes& aim, const Spray& spray, int32_t means) {
  Q3Game& g = shot.g;
  int32_t summed[gc::kQ3MaxClients] = {};
  sh::Vec3f met_at[gc::kQ3MaxClients];
  bool counted = false;
  const auto count_once = [&](const Q3Ent& target) {
    if (counted || !q3_counts_as_hit(g, target, shot.me())) return;
    counted = true;
    ++shot.c.accuracy_hits;
  };
  for (int i = 0; i < spray.count; ++i) {
    const float aside = g.rand.spread() * spray.across;
    const float over = g.rand.spread() * spray.up;
    const sh::Vec3f way = sh::mad(sh::mad(aim.forward, aside, aim.right), over, aim.up);
    gc::Q3Trace hit = shot.line(sh::mad(shot.muzzle, spray.reach, way));
    if (hit.fraction >= 1 || !takes_mark(hit)) continue;
    Q3Ent& target = g.ents[hit.entity];
    if (is_flesh(target) && spray.one_blow) {
      summed[hit.entity] += spray.each;
      met_at[hit.entity] = hit.end;
    } else if (target.take_damage) {
      count_once(target);
      shot.hurt(target, hit.end, spray.each, means, spray.knock);
    } else {
      hit.end = gc::q3_snap_towards(hit.end, shot.muzzle);
      Q3Ent& told = q3_temp_entity(g, hit.end, gc::kQ3EvBulletHitWall);
      told.s.other_entity = shot.me();
      told.s.event_parm = q3_dir_byte(hit.normal);
      told.s.weapon = worn_slot(shot);
    }
  }
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (summed[n] == 0) continue;
    Q3Ent& target = g.ents[n];
    count_once(target);
    if (q3_lent_arm(g.set.wear, shot.by.s.weapon) != nullptr) {  // nobody draws its rounds himself
      Q3Ent& told = q3_temp_entity(g, met_at[n], gc::kQ3EvBulletHitFlesh);
      told.s.other_entity = shot.me();
      told.s.event_parm = n;
      told.s.weapon = shot.by.s.weapon;
    }
    shot.hurt(target, met_at[n], summed[n], means);
  }
}

// The beam: the row's damage to each thing on a middle line and one 16 units to each side of it,
// once each, and the mark of the middle line.
void worn_beam(Shot& shot, const profiles::WeaponRow& row, int32_t means) {
  const gc::Q3Trace middle = shot.reach(row.reach);
  const sh::Vec3f side = shot.aim.right * 16.0f;
  const sh::Vec3f far = sh::mad(shot.muzzle, row.reach, shot.aim.forward);
  int32_t met[3] = {gc::kQ3EntityNone, gc::kQ3EntityNone, gc::kQ3EntityNone};
  for (int i = 0; i < 3; ++i) {
    const sh::Vec3f off = i == 0 ? sh::Vec3f{} : i == 1 ? side : side * -1.0f;
    const gc::Q3Trace hit =
        i == 0 ? middle
               : q3_shot_trace(shot.g, *shot.hits, shot.muzzle + off, far + off, shot.me());
    if (hit.entity >= gc::kQ3EntityWorld || hit.entity == met[0] || hit.entity == met[1]) continue;
    Q3Ent& target = shot.g.ents[hit.entity];
    if (!target.take_damage) continue;
    met[i] = hit.entity;
    shot.hurt(target, hit.end, shot.hurts(static_cast<int32_t>(row.damage)), means);
    if (is_flesh(target)) shot.count_hit(target);
  }
  if (middle.entity == gc::kQ3EntityNone) return;
  const Q3Ent& ended_on = shot.g.ents[middle.entity];
  if (is_flesh(ended_on))
    mark_flesh(shot, middle, ended_on);
  else if (takes_mark(middle))
    mark(shot.g, middle, gc::kQ3EvMissileMiss);
}

// A weapon whose row says all of its shot (ours, `Q3Wear::by_row`): a missile leaves as the slot's
// own does, at the row's speed, and a grenade of ours comes off a wall as this game's.
void fire_by_row(Shot& shot, const profiles::WeaponRow& row, int32_t weapon) {
  using profiles::Fire;
  const int32_t means = gc::q3_arm(weapon).means;
  if (row.fire == Fire::pellets) {
    const auto each = shot.hurts(static_cast<int32_t>(row.damage));
    // The last shell alone fires one barrel of two.
    const bool half = row.cost > 1 && shot.c.worn_spent < row.cost;
    return worn_pellets(shot, shot.aim,
                        {.count = half ? row.count * shot.c.worn_spent / row.cost : row.count,
                         .across = row.spread,
                         .up = row.spread,
                         .reach = row.reach,
                         .each = each},
                        means);
  }
  if (row.fire == Fire::beam) {
    if (row.splash > 0 && shot.by.water_level > 1) return worn_discharge(shot, row, weapon);
    return worn_beam(shot, row, means);
  }
  if (q3_lent_arm(shot.g.set.wear, weapon) != nullptr &&
      (row.fire == Fire::melee || row.fire == Fire::flame))  // it hurts after this moment
    return q3_lent_swing(shot.g, shot.by, weapon);
  if (row.fire == Fire::melee) return worn_cut(shot, row, means);
  if (row.fire == Fire::rail) {
    gc::Q3Arm rail = gc::q3_arm(weapon);
    rail.damage = rail.damage_team = static_cast<int32_t>(row.damage);
    rail.reach = row.reach;
    shoot(shot, rail);
    return;
  }
  if (row.fire != Fire::grenade && row.fire != Fire::rocket) return;
  gc::Q3Missile thrown{};
  thrown.damage = static_cast<int32_t>(row.damage);
  thrown.blast = static_cast<int32_t>(row.splash);
  thrown.radius = q3_row_blast(row);
  thrown.life_ms = whole_ms(row.life);
  thrown.falls = thrown.bounces = row.fire == Fire::grenade;
  sh::Vec3f way = shot.aim.forward;
  if (thrown.falls) {
    way.z += gc::kQ3GrenadeLoft;
    sh::normalize(way);
  }
  launch_worn(shot, weapon, flight(shot, shot.muzzle, way * row.reach, thrown.falls), thrown);
}

void fire_worn(Shot& shot, const profiles::WeaponRow& row, int32_t weapon) {
  // A shot that takes two rounds fired on the last one is the lighter weapon's.
  const bool whole = !(row.cost > 1 && shot.c.worn_spent == 1);
#if SE_REMIX_Q2_Q3
  if (profiles::fire_is_q2(row.fire)) return fire_worn_q2(shot, row, weapon, whole);
#endif
#if SE_REMIX_Q1_Q3
  return fire_worn_q1(shot, row, weapon, whole);
#endif
  (void)shot;
  (void)weapon;
  (void)whole;  // read only by the other games' weapons this build holds
}

}  // namespace

bool q3_counts_as_hit(const Q3Game& g, const Q3Ent& target, int32_t attacker) {
  if (attacker < 0 || !is_flesh(target)) return false;
  const Q3Ent& by = g.ents[attacker];
  if (!by.is_client || &by == &target) return false;
  const bool alive = g.client_of(target).ps.stats[gc::kQ3StatHealth] > 0;
  return alive && !q3_same_team(g, target, by);
}

namespace {

// A shot's line with everyone where he stands in the space.
gc::Q3Trace line_as_placed(Q3Game& g, const sh::HitRules& hits, sh::Vec3f start, sh::Vec3f end,
                           int32_t pass) {
  const auto own = [&] {
    return q3_trace(g.space, g.ents, start, {}, {}, end, pass, gc::kQ3MaskShot);
  };
  if (&hits == &sh::kQ3Hits) return own();
  // The living players stand aside while the game's own trace finds what else the line meets;
  // then each is met in the set's box, and the nearest of all is the line's end.
  int32_t aside[gc::kQ3MaxClients];
  int count = 0;
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    Q3Ent& e = g.ents[n];
    if (n == pass || !e.in_use || !e.r.linked || !is_flesh(e) || e.health <= 0) continue;
    aside[count++] = n;
    q3_unlink(g.space, e);
  }
  gc::Q3Trace best = own();
  for (const int32_t n : std::span(aside).first(static_cast<size_t>(count))) {
    Q3Ent& e = g.ents[n];
    q3_link(g.space, e);
    const bool ducked = e.r.maxs.z < kPlayerTop;
    const sh::ShotMeet met =
        sh::shot_meets(hits, start, end, sh::shot_box(hits, e.r.origin, ducked, e.r.maxs.z));
    if (met.fraction >= best.fraction) continue;
    best = {};
    best.fraction = met.fraction;
    best.normal = met.normal;
    best.contents = gc::kQ3Body;
    best.entity = n;
  }
  best.end = start + (end - start) * best.fraction;
  return best;
}

}  // namespace

gc::Q3Trace q3_shot_trace(Q3Game& g, const sh::HitRules& hits, sh::Vec3f start, sh::Vec3f end,
                          int32_t pass) {
  const auto line = [&] { return line_as_placed(g, hits, start, end, pass); };
  if (g.lag.shooter < 0) return line();
  Q3LagBodies bodies{g};
  return sh::antilag_shot(
      bodies, g.lag.shooter,
      [&g](int n, sh::AntilagPlace& then) {
        return sh::antilag_past(sh::antilag_ring(g.lag.history, n), g.lag.moment, then);
      },
      line,
      [&g](const gc::Q3Trace& hit) {
        return hit.fraction < 1 && hit.entity < g.level.max_clients ? hit.entity : -1;
      },
      [&](int n) { return !g.set.antilag_cover || bodies.clear(n, start, pass); });
}

bool q3_check_gauntlet_attack(Q3Game& g, Q3Ent& e) {
  const gc::Q3Arm& fist = gc::q3_arm(gc::kQ3Gauntlet);
  const Q3LagScope lag(g, e);
  Shot shot = take_aim(g, e);
  return shoot(shot, fist);
}

void q3_fire_weapon(Q3Game& g, Q3Ent& e) {
  const int32_t weapon = e.s.weapon;
  const gc::Q3Arm& arm = gc::q3_arm(weapon);
  const Q3LagScope lag(g, e);
  Shot shot = take_aim(g, e);
  const profiles::WeaponRow* worn =
      g.set.wear != nullptr && weapon >= 0 && weapon < gc::kQ3WeaponCount ? g.set.wear->arm[weapon]
                                                                          : nullptr;
  if (worn != nullptr) {
    if (worn->fire != profiles::Fire::melee) ++shot.c.accuracy_shots;
    shot.hits = g.set.wear->hits;
    if (g.set.wear->by_row) return fire_by_row(shot, *worn, weapon);
    return fire_worn(shot, *worn, weapon);
  }
  if (weapon != gc::kQ3Gauntlet && weapon != gc::kQ3GrapplingHook)
    shot.c.accuracy_shots += weapon == gc::kQ3Nailgun ? gc::kQ3NailCount : 1;
  const float harm = shot.harm;
  switch (arm.shot) {
    case gc::Q3Shot::bullet:
    case gc::Q3Shot::pellets:
    case gc::Q3Shot::beam:
    case gc::Q3Shot::rail:
      shoot(shot, arm);
      return;
    case gc::Q3Shot::missile:
      return fire_missile(shot, weapon);
    case gc::Q3Shot::hook:
      return fire_hook(shot);
    case gc::Q3Shot::nails:
      return q3_fire_nails(g, e, shot.muzzle, shot.aim, harm);
    case gc::Q3Shot::mine:
      return q3_fire_mine(g, e, shot.muzzle, shot.aim.forward, harm);
    case gc::Q3Shot::melee:  // the gauntlet hurts while it is held, not when it "fires"
    case gc::Q3Shot::none:
      return;
  }
}

Q3Ent& q3_launch_on(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path,
                    const gc::Q3Missile& row) {
  return launch(g, owner, weapon, path, row);
}

Q3Ent& q3_launch_missile(Q3Game& g, Q3Ent& owner, int32_t weapon, sh::Vec3f start, sh::Vec3f aim) {
  return launch(g, owner, weapon, gc::q3_throw(weapon, start, aim, g.level.time));
}

void q3_weapon_hook_free(Q3Game& g, Q3Ent& hook) {
  Q3Client& owner = g.clients[hook.parent];
  owner.ps.move_flags &= ~gc::kQ3MfGrapplePull;
  owner.hook = -1;
  q3_free(g, hook);
}

void q3_fire_charged(Q3Game& g, Q3Ent& e) {
#if SE_REMIX_Q2_Q3
  fire_owed_q2(g, e);
#else
  (void)g;
  (void)e;  // Quake II's chaingun and BFG are worn only in a build with Quake II
#endif
}

void q3_worn_cut_lands(Q3Game& g, Q3Ent& e, const profiles::WeaponRow& row) {
  const Q3LagScope lag(g, e);
  Shot shot = take_aim(g, e);
  shot.hits = g.set.wear->hits;
#if SE_REMIX_Q1_Q3
  if (!g.set.wear->by_row) return cut_worn_q1(shot);
#endif
  worn_cut(shot, row, gc::q3_arm(gc::kQ3Gauntlet).means);
}

void q3_weapons_think(Q3Game& g, Q3Ent& e) {
  if (e.s.weapon == gc::kQ3ProxLauncher) return q3_mine_think(g, e);  // Team Arena's mines
  if (e.think == Q3Think::missile_explode) return q3_missile_time_out(g, e);
  // A hook still flying when its time is up is lost; a landed one follows whom it caught, once.
  if (e.s.type != gc::kQ3KindGrapple) return q3_weapon_hook_free(g, e);
  if (e.enemy >= 0) q3_set_origin(e, gc::q3_snap_towards(middle_of(g.ents[e.enemy]), e.r.origin));
  gc::q3_put(g.clients[e.parent].ps.grapple_point, e.r.origin);
}

}  // namespace shooters_edge::server
