// Quake II's monsters' shots: the aim and its spread, blows within reach, and every kind of shot an
// attack fires (q2_monster_ai.hpp; the numbers are the roster's, q2_monster_kinds.hpp).
//
// ge:summary Quake II's monsters' aim and shots: spread, blows, bolts, rockets, rails, beams
// ge:keywords q2 monsters monster-shots aim spread blow bolt rocket rail bfg drain sweep leap
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#include "shooters_edge/games/q2/server/q2_monster_ai.hpp"

#include <algorithm>
#include <cstdlib>
#include <string_view>

#include "core/prng.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monster_host.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server::monster_ai {

namespace gc = ge::classic;

// The enemy's eye, `lead` s along his motion.
sh::Vec3f mark(const Q2Server& s, const Q2Monster& m, float lead) {
  if (m.blind) return m.blind_at;  // Ground Zero's blind fire: where he was last seen
  return foe_eye(s, m.enemy) + foe_velocity(s, m.enemy) * lead;
}

sh::Vec3f aim_point(Q2Server& s, Q2Monster& m, const Attack& a, sh::Vec3f from) {
  MonsterHost h{s, m};
  return acts::aim_point(h, a, from);
}
sh::Vec3f aim(Q2Server& s, Q2Monster& m, const Attack& a, sh::Vec3f from) {
  MonsterHost h{s, m};
  return acts::aim(h, a, from);
}

int cause_of(const Q2Monster& m) {
  switch (attack_of(m).words) {
    case gc::roster::Words::light:
      return kSqByLaser;  // "saw the light."
    case gc::roster::Words::hurt:
      return kSqByGotta;  // "that's gotta hurt."
    case gc::roster::Words::usual:
      break;
  }
  return kSqByMonster + m.kind;
}

// A blow of `dmg` from `m` on its foe: a player hurt as by a monster, a monster as by this one.
void hurt_foe(Q2Server& s, const Q2Monster& m, int dmg, sh::Vec3f dir) {
  if (m.enemy >= 0) {
    const FightBlowFrom by(s, m.entity);
    fight_hurt(s, m.enemy, -1, {}, dmg, 0, cause_of(m));
    return;
  }
  if (const Q2Monster* o = foe_monster(s, m.enemy))
    monster_damage(s, o->entity, foe_of_entity(m.entity), dmg, dir);
  else if (foe_missile(m.enemy) >= 0)  // Ground Zero's tesla
    gz_tesla_damage(s, foe_missile(m.enemy), dmg);
  else  // a thing an anger set it on (a wall, a point); none for no foe
    map_damage(s, foe_entity(m.enemy), foe_of_entity(m.entity), dmg, dir);
}

const Attack& attack_at(const Q2Monster& m, int i) {
  return i < 2 ? kind(m).melee[i] : kind(m).missile[i - 2];
}
const Attack& attack_of(const Q2Monster& m) { return attack_at(m, m.attack); }

// A beam of a laser from `m`'s gun, or its eye `i` of two side by side, at its enemy's
// middle: through every body on it to the first wall, `a.damage` to each, sparks where it stops,
// drawn as the monster's beam for this frame and the next.
void MonsterHost::beam(const Attack& a, int i) {
  const Q2Entity& e = body(s, m);
  sh::Vec3f from;
  if (a.count == 1) {
    from = beam_muzzle(s, m, a);
  } else {
    const sh::ViewAxes ax = sh::angle_vectors({0, e.angles.y, 0});
    from = e.origin + ax.forward * 8.0f + ax.right * (i == 0 ? -4.0f : 4.0f) + sh::Vec3f{0, 0, 32};
  }
  sh::Vec3f lo, hi;
  foe_box(lo, hi);
  sh::Vec3f d = foe_at(s, m.enemy) + (lo + hi) * 0.5f - from;
  sh::normalize(d);
  const LaserEnd end = fight_laser(s, from, from + d * 2048.0f, a.damage, -1, m.entity);
  beam_show(s, m, i, from, end.at, false);
  if (i == 0 && random01(s) < 0.2) sound(s, m.entity, "misc/lasfly.wav", 3);
  if (end.normal.x == 0 && end.normal.y == 0 && end.normal.z == 0) return;
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = kEveryone;
  ev.origin = end.at;
  ev.values[0] = end.normal.x;
  ev.values[1] = end.normal.y;
  ev.values[2] = end.normal.z;
  ev.values[3] = 10;
  ev.level = 240;
  ev.text = "te_laser_sparks";
  event(s, std::move(ev));
}

void MonsterHost::duck_box(bool down) {
  e().maxs.z += down ? -kDuckDrop : kDuckDrop;
  if (!down) m.next_duck = s.level_time + 0.5;  // Ground Zero's next duck no sooner
}
void MonsterHost::grenade(const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
  fight_monster_launch(s, m.entity, SqShot::grenade, from, dir, a.damage, a.speed, cause_of(m));
}
void MonsterHost::rocket(const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
  fight_monster_launch(s, m.entity, shot_of(a, SqShot::rocket), from, dir, a.damage, a.speed,
                       cause_of(m));
}
void MonsterHost::ball(const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
  fight_monster_bfg(s, m.entity, from, dir, a.speed, a.damage, a.reach, cause_of(m));
}
void MonsterHost::rail(const Attack& a, sh::Vec3f from, sh::Vec3f to) {
  // Ground Zero's: never from a muzzle inside a wall (no shot through it).
  if (s.opt.pack == gc::Q2Pack::ground_zero &&
      (map_contents(s, from) & (sh::kSqSolid | sh::kSqWindow)) != 0)
    return;
  fight_monster_rail(s, m.entity, from, to, a.damage, a.kick, cause_of(m));
}
void MonsterHost::leap(sh::Vec3f velocity) {
  lift();
  m.velocity = velocity;
  m.on_ground = false;
  m.leaping = true;
  sound(s, m.entity, kind().sight);
}

// One frame's shots of attack `a` (`n` the shot's number in its loop).
void shoot(Q2Server& s, Q2Monster& m, const Attack& a, int n) {
  MonsterHost h{s, m};
  acts::shoot(m, h, a, n);
}

SqShot shot_of(const Attack& a, SqShot usual) {
  switch (a.shot) {
    case gc::roster::Shot::ripper:
      return SqShot::ripper;
    case gc::roster::Shot::blue_bolt:
      return SqShot::blue_bolt;
    case gc::roster::Shot::plasma:
      return SqShot::plasma;
    case gc::roster::Shot::heat_rocket:
      return SqShot::heat_rocket;
    case gc::roster::Shot::spit:
      return SqShot::spit;
    case gc::roster::Shot::green_bolt:
      return SqShot::green_bolt;
    case gc::roster::Shot::usual:
      break;
  }
  return usual;
}

int shield_take(Q2Server& s, Q2Monster& m, int damage, sh::Vec3f dir) {
  const int covered = std::min(damage * 2 / 3, m.shield * 2);
  if (covered <= 0) return damage;
  m.shield -= (covered + 1) / 2;
  const Q2Entity& e = body(s, m);
  sh::Vec3f way = dir;
  if (sh::normalize(way) == 0) way = forward_of(e.angles.y) * -1.0f;
  m.shield_flash = fight_power_hit(s, e.origin + way * -16.0f, way * -1.0f, true);
  return damage - covered;
}

}  // namespace shooters_edge::server::monster_ai
