// Quake's monsters' attacks in the campaign: defs/q1_monster_attacks.hpp over the campaign's world,
// the monster `self`. What an attack does and when is that code's; here is what the campaign makes
// of a blow, a pellet, a thing thrown and a stroke of lightning.
//
// ge:summary Quake's monsters' attacks in the campaign: the host of the shared attack code
// ge:keywords campaign q1-monsters q1_acts host one-path monster-attack leap homing-ball
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#include "shooters_edge/games/q1/server/rules_campaign_q1_acts.hpp"

#include "shooters_edge/games/q1/defs/q1_muzzles.hpp"

namespace shooters_edge::server::rules::campaign {

namespace acts = ge::classic::q1_acts;

namespace {

struct Acts {
  A& q;
  std::string_view kind;
  int32_t me = q.self();

  int32_t foe() { return q.i(me, q.L.f.enemy); }
  float roll() { return q.random(); }
  float foe_dist() { return enemy_distance(q); }
  bool sees_foe() { return can_see(q, foe()); }
  void aim() { face_enemy(q); }
  void charge(float dist) { ai_charge(q, dist); }
  void say(acts::Voice v, std::string_view sound) {
    q.sound(me, v == acts::Voice::weapon ? kChanWeapon : kChanVoice, q.s(st_of(sound)), 1,
            kAttnNorm);
  }
  void flash(bool lit) {
    const float e = q.f(me, q.L.f.effects);
    q.set_f(me, q.L.f.effects, lit ? bor(e, kEfMuzzleflash) : e - band(e, kEfMuzzleflash));
  }
  Vec3 foe_eye() { return enemy_origin(q) + q.v(foe(), q.L.f.view_ofs); }
  void pellets(int count, float points, float spread) {
    const Vec3 from = q1_weapon_at(q, kind);
    aim_along(q, foe_eye() - from);
    fire_pellets_from(q, from, static_cast<float>(count), points, spread, 2048);
  }
  void blow(int draws, float factor) { melee_blow_n(q, static_cast<float>(draws), factor); }
  void claws(float points) {
    q.set_i(foe(), f_deathtype, q.s(s_eviscerated));
    damage(q, foe(), me, me, points);
  }
  void hurl(const acts::Thrown& t, int n, float aside);
  void stroke(float reach, float points) {
    const Vec3 from = q1_weapon_at(q, kind);
    const Vec3 dir = q.normalize(foe_eye() - from);
    q.traceline(from, from + dir * reach, 1, me);
    effect_beam(q, from, q.gv(q.L.g.trace_endpos));
    q.traceline(from, from + dir * reach, 0, me);
    const int32_t hit = q.gi(q.L.g.trace_ent);
    if (!on(q.f(hit, q.L.f.takedamage))) return;
    q.set_i(hit, f_deathtype, q.s(s_struck_by_lightning));
    damage(q, hit, me, me, points);
  }
  float claw() { return q.f(me, f_claw_factor); }
  void set_claw(float factor) { q.set_f(me, f_claw_factor, factor); }
};

void Acts::hurl(const acts::Thrown& t, int n, float aside) {
  const int32_t m =
      monster_missile_from(q, q1_weapon_at(q, kind, n), q.s(st_of(t.model)), t.speed, t.hit, t.lob);
  if (aside != 0) {
    const Vec3 v = q.v(m, q.L.f.velocity) + q.v_right() * aside * t.speed;
    q.set_v(m, q.L.f.velocity, q.normalize(v) * t.speed);
    q.set_v(m, q.L.f.angles, q.vectoangles(q.v(m, q.L.f.velocity)));
  }
  switch (t.what) {
    case acts::Throw::laser:
      q.set_i(m, f_deathtype, q.s(s_lasered));
      return;
    case acts::Throw::spit:
      q.set_i(m, f_deathtype, q.s(s_spat_on));
      return;
    case acts::Throw::magic:
      q.set_i(m, f_deathtype, q.s(s_burned_by_magic));
      return;
    case acts::Throw::flesh:
      q.set_i(m, f_deathtype, q.s(s_hit_by_flesh));
      return;
    case acts::Throw::grenade:
      q.set_f(m, q.L.f.movetype, kMovetypeBounce);
      q.set_v(m, q.L.f.avelocity, {300, 300, 300});
      q.set_i(m, q.L.f.touch, q.fn(fn_ogre_grenade_touch));
      q.set_i(m, q.L.f.think, q.fn(fn_ogre_grenade_blast));
      q.set_f(m, q.L.f.nextthink, q.time() + t.life);
      return;
    case acts::Throw::ball:
      q.set_i(m, q.L.f.enemy, foe());
      q.set_i(m, q.L.f.touch, q.fn(fn_caster_ball_touch));
      q.set_i(m, q.L.f.think, q.fn(fn_caster_ball_home));
      q.set_f(m, q.L.f.nextthink, q.time() + 0.1f);
      q.set_f(m, f_attack_finished, q.time() + t.life);
      return;
  }
}

}  // namespace

bool attack_on(A& q, Fn think, std::string_view kind, acts::Slot slot) {
  think_again(q, think);
  anim_tick(q);
  Acts h{q, kind};
  return acts::step(h, kind, slot, static_cast<int>(anim_step(q)));
}

void attack_step(A& q, Fn think, std::string_view kind, acts::Slot slot) {
  if (!attack_on(q, think, kind, slot)) monster_run(q);
}

void leap_at(A& q, std::string_view kind, Fn touch) {
  const acts::Leap l = acts::leap_of(kind);
  leap_off(q, l.along, l.up, touch);
  if (!l.goes.empty()) q.sound(q.self(), kChanVoice, q.s(st_of(l.goes)), 1, kAttnNorm);
}

void leap_strikes(A& q, std::string_view kind, St words) {
  const acts::Leap l = acts::leap_of(kind);
  const int32_t me = q.self();
  const int32_t other = q.other();
  const bool hurts = q.f(other, q.L.f.takedamage) != 0;
  const bool fast = q.vlen(q.v(me, q.L.f.velocity)) > l.fast;
  if (!(hurts & fast)) return;
  q.set_i(other, f_deathtype, q.s(words));
  damage(q, other, me, me, l.hit + l.hit_more * q.random());
  q.set_i(q.self(), q.L.f.touch, q.fn(fn_noop));
}

}  // namespace shooters_edge::server::rules::campaign
