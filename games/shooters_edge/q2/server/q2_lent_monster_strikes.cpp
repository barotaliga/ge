// WHAT A LENT MONSTER'S ATTACKS DO IN QUAKE II'S RULES (classic/lent_monsters.hpp's `LentStrike`):
// its bullets and its blasts by Quake II's own, its fire by the shared flamethrower's
// (q2_lent_arms.cpp's `lent_flames`), each with the harm, the reach and the speed its row gives it.
// The shared think says when (q2_lent_monsters.cpp).
//
// What it throws is a `Q2Missile` with `lent` set to its attack: it flies here (`lent_missile`),
// a grenade falling and bouncing, a spirit coming round after its prey, the others straight.
//
// ge:summary Lent monsters' attacks in Quake II's rules: rounds, missiles, fire, leaps, arcs
// ge:keywords q2 lent-monsters cr_monsters lent_strikes lent_missile grenade spirit homing leap
// ge:keywords flame arc burst lent_obituary
// ge:skill shooter
// ge:test tests/shooters_edge_q2_lent_monsters_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/q2/server/q2_fight_internal.hpp"
#include "shooters_edge/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/q2/server/q2_lent_monsters_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_lent;
using gc::LentAttack;
using gc::LentStrike;
namespace mind = monster_ai;
namespace fight = detail::q2_fight;

namespace {

constexpr float kSpiritTurns = 0.35f;  // how far a spirit comes round toward its foe a think
constexpr float kTurnsOver = 10;       // units over its prey's middle one that turns at him aims
constexpr float kFlameReach = 400;     // units a stream burns when its row doesn't say
constexpr float kFlameLife = 0.8f;     // s a flame burns, likewise
constexpr float kFlameWide = 0.2f;     // its width at the end, a share of its reach, likewise
constexpr float kFar = 8192;
constexpr float kBeyond = 40;  // a blast reaches its points and this far

// A cause: a row's place and its attack's, past every other cause.
constexpr int kSqByLent = 16000;
constexpr int kMostAttacks = 16;

const LentAttack* attack_of(int kind, int attack) {
#if SE_BUILT_Q1
  if (!lent_kind(kind)) return quake_thrown(attack);
#endif
  const gc::LentMonster* k = lent_row(kind);
  if (k == nullptr || attack < 0 || size_t(attack) >= k->attacks.size()) return nullptr;
  return &k->attacks[size_t(attack)];
}
int place_of(const Q2Monster& m, const LentAttack& a) {
  const gc::LentMonster* k = lent_row(m.kind);
  return k != nullptr ? static_cast<int>(&a - k->attacks.data()) : 0;
}

sh::Vec3f unit(sh::Vec3f v) {
  sh::normalize(v);
  return v;
}

// Its muzzle by the way it faces; its eye when something stands between.
sh::Vec3f muzzle(const Q2Server& s, const Q2Monster& m, const LentAttack& a) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  const sh::Vec3f eye = mind::eye(e, monster_kind(m.kind));
  const sh::ViewAxes ax = sh::angle_vectors({0, e.angles.y, 0});
  const sh::Vec3f at =
      eye + ax.forward * a.from[0] + ax.right * a.from[1] + sh::Vec3f{0, 0, a.from[2]};
  return map_trace(s, eye, {}, {}, at, mind::kOpaque, m.entity).fraction < 1 ? eye : at;
}

// Along `to`, off by `spread` of the way at most each way across.
sh::Vec3f aimed(Q2Server& s, sh::Vec3f to, float spread) {
  const sh::Vec3f ahead = unit(to);
  if (spread <= 0) return ahead;
  const sh::Vec3f right = mind::forward_of(mind::yaw_to(ahead) - 90);
  const sh::Vec3f up = sh::cross(right, ahead);
  const float x = mind::crandom(s) * spread;
  const float y = mind::crandom(s) * spread;
  return unit(ahead + right * x + up * y);
}

// A blow on its foe, whatever he is; `kick` away from it.
void hurts(Q2Server& s, const Q2Monster& m, const LentAttack& a, int points) {
  const sh::Vec3f d = unit(mind::foe_at(s, m.enemy) - s.entities[size_t(m.entity)].origin);
  if (m.enemy >= 0) {
    const FightBlowFrom by(s, m.entity);
    fight_hurt(s, m.enemy, -1, d, points, 0, lent_cause(m, a));
    if (a.kick != 0) fight_kick(s, m.enemy, d * a.kick);
  } else if (const Q2Monster* o = mind::foe_monster(s, m.enemy)) {
    monster_damage(s, o->entity, mind::foe_of_entity(m.entity), points, d);
  } else {
    map_damage(s, mind::foe_entity(m.enemy), mind::foe_of_entity(m.entity), points, d);
  }
}

// Whoever is within its reach and in its sight.
void at_hand(Q2Server& s, const Q2Monster& m, const LentAttack& a, sh::Vec3f from, int points) {
  const sh::Vec3f d = mind::foe_at(s, m.enemy) - s.entities[size_t(m.entity)].origin;
  if (a.reach > 0 && sh::length(d) > a.reach) return;
  if (!mind::reaches(s, m, m.enemy, mind::kOpaque)) return;
  if (a.strike == LentStrike::arc)
    fight_monster_line(s, "te_heatbeam", m.entity, from,
                       mind::foe_eye(s, m.enemy) - sh::Vec3f{0, 0, 8});
  hurts(s, m, a, points);
  lent_say(s, m, a.land_sound, kBody);
}

void missile_sound(Q2Server& s, const Q2Missile& p, sh::Vec3f at, std::string_view name) {
  if (!name.empty())
    fight::sound(s, static_cast<int>(fight::missile_row(s, p)), at, std::string(name).c_str());
}

// It is over: its blast, when it has one.
void ends(Q2Server& s, Q2Missile& p, const LentAttack* a, sh::Vec3f at, int ignore,
          int ignore_entity) {
  p.live = false;
  if (p.radius_damage <= 0) return;
  missile_sound(
      s, p, at,
      a != nullptr && !a->blast_sound.empty() ? a->blast_sound : std::string_view(fight::kBoom));
  fight::effect(s, "te_explosion", at);
  fight::blast(s, at, -1, p.radius_damage, p.radius, ignore, p.weapon, false, ignore_entity,
               p.from);
}

// A spirit comes round after its prey.
void turns(const Q2Server& s, Q2Missile& p) {
  if (s.level_time + 0.001 < p.think_at || !mind::foe_alive(s, p.prey)) return;
  p.think_at = s.level_time + double(gc::kLentThink);
  const float speed = sh::length(p.velocity);
  const sh::Vec3f to = unit(mind::foe_eye(s, p.prey) - p.origin);
  p.velocity = unit(unit(p.velocity) + to * kSpiritTurns) * speed;
}

// One that turns straight at its prey every so often (Quake's homing ball), gone when he is dead.
void turns_at(const Q2Server& s, Q2Missile& p, float every_s) {
  if (s.level_time + 0.001 < p.think_at) return;
  p.think_at = s.level_time + double(every_s);
  if (!mind::foe_alive(s, p.prey)) {
    p.live = false;
    return;
  }
  const sh::Vec3f at = mind::foe_at(s, p.prey) + sh::Vec3f{0, 0, kTurnsOver};
  p.velocity = unit(at - p.origin) * sh::length(p.velocity);
}

gc::LentArm arm_of(const LentAttack& a) {
  gc::LentArm arm;
  arm.shot = gc::LentShot::flame;
  arm.refire_s = a.every_s;
  arm.damage = a.damage;
  arm.splash = a.splash > 0 ? a.splash : a.damage;
  arm.reach = a.reach > 0 ? a.reach : kFlameReach;
  arm.life_s = kFlameLife;
  arm.spread = a.spread > 0 ? a.spread : kFlameWide;
  return arm;
}

Q2MonsterFire& fire_of(Q2Server& s, int kind, int attack) {
  for (Q2MonsterFire& f : s.monster_fires)
    if (f.kind == kind && f.attack == attack) return f;
  Q2MonsterFire& f = s.monster_fires.emplace_back();
  f.kind = kind;
  f.attack = attack;
  return f;
}

}  // namespace

namespace detail::q2_lent {

float lent_points(Q2Server& s, const LentAttack& a) {
  const float r = static_cast<float>(monster_ai::random01(s));  // drawn either way
  return a.damage_most > a.damage ? a.damage + r * (a.damage_most - a.damage) : a.damage;
}

void lent_throws(Q2Server& s, const Q2Monster& m, const LentAttack& a, int place, int cause,
                 sh::Vec3f from, sh::Vec3f dir, float harm) {
  Q2Missile* p = fight::new_missile(s);
  if (p == nullptr) return;
  *p = {};
  p->live = true;
  p->kind = a.strike == LentStrike::grenade  ? SqShot::grenade
            : a.strike == LentStrike::rocket ? SqShot::rocket
                                             : SqShot::bolt;
  p->from = m.entity;
  p->lent = place;
  p->weapon = cause;
  p->origin = from;
  p->velocity = dir * a.speed + sh::Vec3f{0, 0, a.rise};
  p->dies_at = s.level_time + double(a.life_s);
  p->damage = static_cast<int>(lent_points(s, a) * harm);
  p->radius_damage = static_cast<int>(a.splash * harm);
  p->radius = static_cast<float>(p->radius_damage) + kBeyond;
  p->prey = m.enemy;
  p->think_at = s.level_time + double(gc::kLentThink);
}

int lent_cause(const Q2Monster& m, const LentAttack& a) {
  return kSqByLent + (m.kind - kLentKinds) * kMostAttacks +
         std::min(place_of(m, a), kMostAttacks - 1);
}

}  // namespace detail::q2_lent

std::string_view lent_obituary(int cause) {
  if (cause < kSqByLent) return {};
  const int i = cause - kSqByLent;
  const LentAttack* a = attack_of(kLentKinds + i / kMostAttacks, i % kMostAttacks);
  return a != nullptr ? a->death : std::string_view();
}

void lent_strikes(Q2Server& s, Q2Monster& m, const LentAttack& a, float spread, float harm) {
  if (!mind::foe_alive(s, m.enemy)) return;
  Q2Entity& e = s.entities[size_t(m.entity)];
  lent_say(s, m, a.fire_sound, kWeapon);
  const sh::Vec3f from = muzzle(s, m, a);
  const sh::Vec3f to = mind::foe_eye(s, m.enemy) - from;
  const auto points = [&] { return static_cast<int>(lent_points(s, a) * harm); };
  switch (a.strike) {
    case LentStrike::blow:
    case LentStrike::arc:
      at_hand(s, m, a, from, points());
      return;
    case LentStrike::rounds:
      fight_monster_line(s, "te_monster_flash.gun", m.entity, from, from + unit(to) * 16.0f);
      for (int i = 0; i < a.count; i++) {
        const sh::Vec3f end = from + aimed(s, to, spread) * (a.reach > 0 ? a.reach : kFar);
        const int hit = points();
        fight_monster_bullet(s, m.entity, from, end, hit, hit, lent_cause(m, a));
      }
      return;
    case LentStrike::grenade:
    case LentStrike::rocket:
    case LentStrike::spirit:
    case LentStrike::bolt:
      for (int i = 0; i < a.count; i++)
        lent_throws(s, m, a, place_of(m, a), lent_cause(m, a), from, aimed(s, to, spread), harm);
      return;
    case LentStrike::flame: {
      Q2MonsterFire& f = fire_of(s, m.kind, place_of(m, a));
      lent_fire_shot(f.fire, arm_of(a), kLentFireMonsters + m.entity, s.level_time);
      return;
    }
    case LentStrike::leap:  // off the ground at him
      e.origin.z += 1;
      m.velocity = mind::forward_of(e.angles.y) * a.speed + sh::Vec3f{0, 0, a.rise};
      m.on_ground = false;
      m.leaping = true;
      m.struck = false;
      return;
    case LentStrike::burst: {
      if (gc::lent_gesture(a)) return;
      const int all = static_cast<int>((a.splash > 0 ? a.splash : lent_points(s, a)) * harm);
      lent_say(s, m, a.blast_sound, kBody);
      fight::effect(s, "te_explosion", e.origin);
      const sh::Vec3f at = e.origin;
      fight::blast(s, at, -1, all, static_cast<float>(all) + kBeyond, -1, lent_cause(m, a), false,
                   m.entity, m.entity);
      return;
    }
  }
}

bool lent_missile(Q2Server& s, Q2Missile& p) {
  if (p.lent < 0) return false;
  const int by = monster_index(s, p.from);
  const LentAttack* a = by >= 0 ? attack_of(s.monsters[size_t(by)].kind, p.lent) : nullptr;
  if (s.level_time + 0.001 >= p.dies_at) {
    ends(s, p, a, p.origin, -1, -1);
    return true;
  }
  if (p.resting) return true;
  if (a != nullptr && a->strike == LentStrike::spirit) turns(s, p);
  if (a != nullptr && a->turns_s > 0) turns_at(s, p, a->turns_s);
  if (!p.live) return true;
  const bool bounces = p.kind == SqShot::grenade;
  const bool falls = bounces || (a != nullptr && a->falls);
  if (falls) p.velocity.z -= static_cast<float>(s.cvars.find("sv_gravity")->number) * s.step;
  const sh::Vec3f to = p.origin + p.velocity * s.step;
  const Line l = fight::shoot_line(s, p.origin, to, 0, p.from);
  const bool monster =
      l.player < 0 && l.fraction < 1 && l.mover >= 0 && monster_index(s, l.mover) >= 0;
  if (l.player >= 0 || monster) {  // a body takes the hit; a blast leaves it out
    if (monster) {
      monster_damage(s, l.mover, mind::foe_of_entity(p.from), p.damage, p.velocity, false, &l.end);
    } else {
      const FightBlowFrom from(s, p.from);
      fight_hurt(s, l.player, -1, p.velocity, p.damage, p.damage, p.weapon);
      if (a != nullptr && a->kick != 0) fight_kick(s, l.player, unit(p.velocity) * a->kick);
    }
    if (p.radius_damage <= 0 && a != nullptr) missile_sound(s, p, l.end, a->land_sound);
    const bool spared = p.damage > 0;  // one with no hit of its own does it all by its blast
    ends(s, p, a, l.end, spared ? l.player : -1, spared && monster ? l.mover : -1);
    return true;
  }
  if (l.fraction >= 1) {
    p.origin = to;
    return true;
  }
  if (l.sky) {
    p.live = false;
    return true;
  }
  if (bounces) {  // a bounce off the wall
    p.origin = l.end + l.normal * 0.1f;
    p.velocity = p.velocity - l.normal * (1.5f * sh::dot(p.velocity, l.normal));
    if (l.normal.z > 0.7f && sh::length(p.velocity) < 60) {
      p.velocity = {};
      p.resting = true;
    }
    missile_sound(s, p, p.origin,
                  a != nullptr && !a->bounce_sound.empty() ? a->bounce_sound : fight::kBounce);
    return true;
  }
  if (l.mover >= 0) map_damage(s, l.mover, -1, p.damage);
  if (p.radius_damage <= 0 && a != nullptr) missile_sound(s, p, l.end, a->land_sound);
  ends(s, p, a, l.end - unit(p.velocity), -1, -1);
  return true;
}

void lent_missile_row(const Q2Server& s, const Q2Missile& p, sh::WorldEntity& r) {
  if (p.lent < 0) return;
  const int by = monster_index(s, p.from);
  const LentAttack* a = by >= 0 ? attack_of(s.monsters[size_t(by)].kind, p.lent) : nullptr;
  if (a == nullptr || a->missile.empty()) return;
  const auto at = std::find(s.models.begin(), s.models.end(), a->missile);
  if (at == s.models.end()) return;
  r.modelindex = static_cast<int>(at - s.models.begin());
  if (p.kind != SqShot::bolt) return;
  r.effects = 0;  // its own, not the blaster's trail, light and hum
  r.render_fx = 0;
  r.loop = 0;
}

void lent_monsters_frame(Q2Server& s) {
  for (Q2MonsterFire& f : s.monster_fires) {
    const LentAttack* a = attack_of(f.kind, f.attack);
    if (a == nullptr) continue;
    const auto thrower = [&](int32_t holder) -> Q2Monster* {
      const int i = monster_index(s, holder - kLentFireMonsters);
      return i >= 0 ? &s.monsters[size_t(i)] : nullptr;
    };
    LentFlames how;
    how.nozzle = [&](int32_t holder, sh::Vec3f& at, sh::Vec3f& way) {
      const Q2Monster* m = thrower(holder);
      if (m == nullptr || m->dead || m->lent_down != 0 || m->water_level > 2 ||
          !mind::foe_alive(s, m->enemy))
        return false;
      at = muzzle(s, *m, *a);
      way = unit(mind::foe_eye(s, m->enemy) - sh::Vec3f{0, 0, 8} - at);
      return true;
    };
    how.harm = [&](int32_t body, int32_t by, int points) {
      const Q2Monster* m = thrower(by);
      if (m == nullptr) return;
      const float harm = m->lent.harm > 0 ? m->lent.harm : 1.0f;
      points = std::max(1, static_cast<int>(static_cast<float>(points) * harm));
      if (body >= kLentFireMonsters) {
        monster_damage(s, body - kLentFireMonsters, mind::foe_of_entity(m->entity), points, {},
                       true);
        return;
      }
      const FightBlowFrom from(s, m->entity);
      fight_hurt(s, body, -1, {}, points, 0, lent_cause(*m, *a));
    };
    lent_flames(s, f.fire, arm_of(*a), how);
  }
}

}  // namespace shooters_edge::server
