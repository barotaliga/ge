// Where a Quake II monster's shot leaves from (q2_monster_ai.hpp § Muzzles): the gun's own place
// by the shot (defs/q2_muzzles.hpp), its flash there, and what stands between the monster and its
// muzzle, which a bullet or a bolt strikes instead of passing through.
//
// ge:summary Quake II's monsters' muzzles: a shot's start, its flash, a muzzle past a wall
// ge:keywords q2 monster muzzle gun-place muzzle-flash barrel blocked-muzzle soldier-stance
// ge:skill shooter
// ge:test tests/shooters_edge_q2_muzzles_test.cpp
#include <algorithm>
#include <string_view>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_muzzles.hpp"
#endif
#include "shooters_edge/games/q2/defs/q2_muzzles.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_monster_ai.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server::monster_ai {

namespace {

// How soldier `m` stands as he fires, by what he is doing.
gc::Q2Stance stance_of(const Q2Monster& m) {
  if (m.dead)
    return m.pose.frame < gc::q2_mind::kDyingShotSecond ? gc::Q2Stance::falling
                                                        : gc::Q2Stance::fallen;
  if (m.duck_frame >= 0) return gc::Q2Stance::ducked;
  if (m.run_shoot >= 0) return gc::Q2Stance::running;
  const gc::SqMonsterPoses* t = gc::sq_monster_poses(looks_like(kind(m)));
  if (t == nullptr) return gc::Q2Stance::first;
  if (t->attack[2][1].none()) return gc::Q2Stance::burst;  // the heavy guard's one attack
  return m.pose.span.first == t->attack[2][1].first ? gc::Q2Stance::second : gc::Q2Stance::first;
}

// The flash a shot of `a` shows; null for one that lights nothing.
const char* flash_of(const Attack& a) {
  if (a.shot == gc::roster::Shot::plasma || a.shot == gc::roster::Shot::spit) return nullptr;
  switch (a.fire) {
    case Fire::bolt:
    case Fire::sweep:
      return "te_monster_flash.blaster";
    case Fire::pellets:
    case Fire::burst:
    case Fire::guns:
      return "te_monster_flash.gun";
    case Fire::grenade:
    case Fire::rockets:
      return "te_monster_flash.rocket";
    case Fire::rail:
      return "te_monster_flash.rail";
    case Fire::bfg:
      return "te_monster_flash.bfg";
    default:
      return nullptr;
  }
}

}  // namespace

sh::Vec3f gun_at(const Q2Entity& e, const gc::Q2Muzzle& gun) {
  const sh::Vec3f ahead = forward_of(e.angles.y), right = forward_of(e.angles.y - 90);
  return e.origin + ahead * gun.ahead + right * gun.right + sh::Vec3f{0, 0, gun.up};
}

Muzzle muzzle_of(const Q2Server& s, const Q2Monster& m, const Attack& a, int n, int barrel) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  const Kind& k = kind(m);
  if (a.shot == gc::roster::Shot::spit) return {gun_at(e, gc::kQ2SpitMouth), 0};
#if SE_BUILT_Q1  // one of Quake's (classic remix): where it shoots from in Quake
  if (const gc::Q1ShotPlace q1 = gc::q1_muzzle(k.classname, n); q1.known)
    return {gun_at(e, {q1.at.ahead, q1.at.right, q1.at.up}), 0};
#endif
  const gc::Q2GunShot g = gc::q2_gun_of(k, a.fire, n, barrel, stance_of(m));
  return {g.at > 0 ? gun_at(e, gc::q2_muzzle(g.at)) : eye(e, k), g.sends};
}

sh::Vec3f lob_aims_from([[maybe_unused]] const Q2Server& s, [[maybe_unused]] const Q2Monster& m,
                        sh::Vec3f from) {
#if SE_BUILT_Q1
  const Kind& k = kind(m);
  if (gc::q1_muzzle(k.classname).known) from.z = eye(s.entities[size_t(m.entity)], k).z;
#endif
  return from;
}

sh::Vec3f beam_muzzle(const Q2Server& s, const Q2Monster& m, const Attack& a) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  const gc::Q2Stance stance = stance_of(m);
  const gc::Q2Muzzle g = gc::q2_muzzle(gc::q2_gun_of(kind(m), a.fire, 0, 0, stance).at);
  sh::Vec3f d = foe_at(s, m.enemy) - e.origin;
  const float flat = sh::length(sh::Vec3f{d.x, d.y, 0});
  const float pitch =
      static_cast<float>(ge::core::libm::atan2(double(-d.z), double(flat)) * (180 / ge::core::kPi));
  const sh::ViewAxes ax = sh::angle_vectors({pitch, yaw_to(d), 0});
  const float across = g.ahead + (stance == gc::Q2Stance::ducked ? -14.0f : 2.0f);
  return e.origin + ax.right * across + ax.up * (g.up + 8) + ax.forward * g.right;
}

void show_flash(Q2Server& s, const Q2Monster& m, const Attack& a, const Muzzle& gun, sh::Vec3f to) {
  const char* flash = flash_of(a);
  if (flash == nullptr) return;
  sh::Vec3f d = to - gun.from;
  sh::normalize(d);
  fight_monster_line(s, flash, m.entity, gun.from, gun.from + d * 16.0f, gun.value);
}

void fire_bullet(Q2Server& s, const Q2Monster& m, const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
  const sh::Vec3f body = s.entities[size_t(m.entity)].origin;
  const bool blocked = fight_line(s, body, from, 0, m.entity).fraction < 1;
  fight_monster_bullet(s, m.entity, blocked ? body : from, blocked ? from : from + dir * 8192,
                       a.damage, a.kick, cause_of(m));
}

void fire_bolt(Q2Server& s, const Q2Monster& m, const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
  const SqShot shot = shot_of(a, SqShot::bolt);
  if (shot != SqShot::plasma) {  // that one bursts wherever it is, as a rocket does
    const sh::Vec3f body = s.entities[size_t(m.entity)].origin;
    const Line l = fight_line(s, body, from, 0, m.entity);
    if (l.fraction < 1) {  // out of the body at what is in the way, there within a step
      dir = from - body;
      const float reach = sh::normalize(dir) * l.fraction;
      from = l.end - dir * std::min(10.0f, reach);
    }
  }
  fight_monster_launch(s, m.entity, shot, from, dir, a.damage, a.speed, cause_of(m));
}

}  // namespace shooters_edge::server::monster_ai
