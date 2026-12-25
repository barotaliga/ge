// WHAT A LENT MONSTER'S ATTACKS DO IN THE CLASSIC CAMPAIGN (classic/lent_monsters.hpp's
// `LentStrike`): its bullets by Quake's pellets, its blasts by Quake's own, its fire by the shared
// flamethrower's (rules_common_flame.cpp), each with the harm, the reach and the speed its row
// gives it. The shared think says when (rules_campaign_lent.cpp).
//
// What it throws keeps the harm of a hit, of its blast and its push in `lent_life0`, and the sound
// it lands with in `noise`; a map loaded in mid flight has them still.
//
// ge:summary Lent monsters' attacks in the classic campaign: rounds, missiles, fire, leaps, arcs
// ge:keywords campaign lent-monsters cr_monsters lent_strikes missile grenade spirit homing leap
// ge:keywords flame arc burst lent_shot_touch
// ge:skill progs shooter
// ge:test tests/shooters_edge_campaign_lent_test.cpp
#include <cstdint>

#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/q1/server/rules_campaign_lent_internal.hpp"

namespace shooters_edge::server::rules::campaign {

using namespace detail::campaign_lent;
using gc::LentAttack;
using gc::LentStrike;

namespace {

constexpr float kSpiritTurns = 0.35f;  // how far a spirit comes round toward its foe a think
constexpr float kFlameLife = 0.8f;     // s a flame burns when its row doesn't say
constexpr float kFlameWide = 0.2f;     // its width at the end, a share of its reach, likewise

float points_of(A& q, const LentAttack& a) {
  const float r = q.random();  // drawn either way
  return a.damage_most > a.damage ? a.damage + r * (a.damage_most - a.damage) : a.damage;
}

// Along `to`, off by `spread` of the way at most each way across: the view vectors left on it.
Vec3 aimed(A& q, Vec3 to, float spread) {
  aim_along(q, to);
  if (spread <= 0) return q.v_forward();
  const float x = crandom(q) * spread, y = crandom(q) * spread;
  return q.normalize(q.v_forward() + q.v_right() * x + q.v_up() * y);
}

void hurts(A& q, int32_t whom, int32_t with, int32_t by, float points, int32_t how, float kick) {
  if (kick != 0) {
    const Vec3 d = q.v(whom, q.L.f.origin) - q.v(with, q.L.f.origin);
    q.set_v(whom, q.L.f.velocity, q.v(whom, q.L.f.velocity) + q.normalize(d) * kick);
  }
  q.set_i(whom, f_deathtype, how);
  damage(q, whom, with, by, points);
}

// A thing thrown from its gun: a grenade falls and bounces, the others fly straight.
void throws(A& q, const LentAttack& a, Vec3 from, float spread, float harm) {
  const int32_t me = q.self();
  const int32_t foe = q.i(me, q.L.f.enemy);
  const bool falls = a.strike == LentStrike::grenade;
  Vec3 to = eye_of(q, foe) - from;
  if (falls) to.z = to.z + from.z - eye_of(q, me).z;
  aim_along(q, aimed(q, to, spread));
  const int32_t model = lent_word(q, a.missile);
  const int32_t m = launch_from(q, from, model != 0 ? model : q.s(s_grenade_mdl),
                                falls ? kMovetypeBounce : kMovetypeFlymissile, a.speed, a.life_s);
  q.set_v(m, q.L.f.velocity, q.v(m, q.L.f.velocity) + Vec3{0, 0, a.rise});
  if (falls) q.set_v(m, q.L.f.avelocity, {300, 300, 300});
  q.set_i(m, q.L.f.classname, q.s(s_monster_missile));
  q.set_v(m, f_lent_life0, {points_of(q, a) * harm, a.splash * harm, a.kick});
  const int32_t lands = lent_word(q, a.splash > 0 ? a.blast_sound : a.land_sound);
  q.set_i(m, q.L.f.noise, lands != 0 ? lands : q.s(s_empty));
  q.set_i(m, q.L.f.touch, q.fn(fn_lent_shot_touch));
  if (a.splash > 0) q.set_i(m, q.L.f.think, q.fn(fn_lent_shot_bursts));
  if (a.strike != LentStrike::spirit) return;
  q.set_i(m, q.L.f.enemy, foe);
  q.set_f(m, f_attack_finished, q.time() + a.life_s);
  q.set_i(m, q.L.f.think, q.fn(fn_lent_spirit_turns));
  q.set_f(m, q.L.f.nextthink, q.time() + gc::kLentThink);
}

// Whoever is within its reach and in its sight.
void at_hand(A& q, const LentAttack& a, float points, int32_t how) {
  const int32_t me = q.self();
  const int32_t foe = q.i(me, q.L.f.enemy);
  if (a.reach > 0 && q.vlen(q.v(foe, q.L.f.origin) - q.v(me, q.L.f.origin)) > a.reach) return;
  if (!can_see(q, foe)) return;
  if (a.strike == LentStrike::arc)
    effect_beam(q, weapon_at(q, a.from[0], a.from[1], a.from[2] + q.v(me, q.L.f.view_ofs).z),
                eye_of(q, foe) - Vec3{0, 0, 8});
  hurts(q, foe, me, me, points, how, a.kick);
  lent_say(q, foe, kChanBody, a.land_sound);
}

}  // namespace

namespace detail::campaign_lent {

void lent_strikes(A& q, const gc::LentMonster& /*k*/, const LentAttack& a, float spread,
                  float harm) {
  const int32_t me = q.self();
  const int32_t foe = q.i(me, q.L.f.enemy);
  lent_say(q, me, kChanWeapon, a.fire_sound);
  const Vec3 from = weapon_at(q, a.from[0], a.from[1], a.from[2] + q.v(me, q.L.f.view_ofs).z);
  const Vec3 to = eye_of(q, foe) - from;
  switch (a.strike) {
    case LentStrike::blow:
      at_hand(q, a, points_of(q, a) * harm, q.s(s_mauled));
      break;
    case LentStrike::arc:
      at_hand(q, a, points_of(q, a) * harm, q.s(s_shafted));
      break;
    case LentStrike::rounds:
      q.set_f(me, q.L.f.effects, bor(q.f(me, q.L.f.effects), kEfMuzzleflash));
      aim_along(q, to);
      fire_pellets_from(q, from, a.count, points_of(q, a) * harm, spread,
                        a.reach > 0 ? a.reach : 8192);
      break;
    case LentStrike::grenade:
    case LentStrike::rocket:
    case LentStrike::spirit:
    case LentStrike::bolt:
      for (int i = 0; i < a.count; i++) throws(q, a, from, spread, harm);
      break;
    case LentStrike::flame: {
      const float reach = a.reach > 0 ? a.reach : 400;
      const float points = points_of(q, a) * harm;
      throw_flame(q, from, aimed(q, to, spread),
                  {reach, kFlameLife, kFlameWide * reach, points, points});
      break;
    }
    case LentStrike::leap:
      q.set_f(me, f_dmg, points_of(q, a) * harm);
      leap_off(q, a.speed, a.rise, fn_lent_leap_touch);
      break;
    case LentStrike::burst:
      if (gc::lent_gesture(a)) break;
      radius_damage(q, me, me, (a.splash > 0 ? a.splash : points_of(q, a)) * harm, me,
                    q.s(s_blown_apart));
      lent_say(q, me, kChanBody, a.blast_sound);
      effect_explosion(q, q.v(me, q.L.f.origin));
      break;
  }
}

}  // namespace detail::campaign_lent

// A leap strikes what it lands on at speed, once.
void lent_leap_touch(A& q) {
  const int32_t me = q.self();
  const int32_t other = q.other();
  if (q.f(me, q.L.f.health) <= 0) return;
  if (on(q.f(other, q.L.f.takedamage))) {
    if (q.vlen(q.v(me, q.L.f.velocity)) <= 200) return;
    q.set_i(me, q.L.f.touch, 0);
    hurts(q, other, me, me, q.f(me, f_dmg), q.s(s_mauled), 0);
    return;
  }
  if (on(band(q.f(me, q.L.f.flags), kFlOnground))) q.set_i(me, q.L.f.touch, 0);
}

// What it threw is over: its blast, when it has one.
void lent_shot_bursts(A& q) {
  const int32_t me = q.self();
  const Vec3 harm = q.v(me, f_lent_life0);
  radius_damage(q, me, q.i(me, q.L.f.owner), harm.y, q.world(), q.s(s_blown_apart));
  const int32_t noise = q.i(me, q.L.f.noise);
  q.sound(me, kChanVoice, q.is(noise, "") ? q.s(s_weapons_r_exp3_wav) : noise, 1, kAttnNorm);
  effect_explosion(q, q.v(me, q.L.f.origin));
  q.remove(me);
}

// It met something: a body takes the hit; a blast goes off on a body or, unless it is a grenade
// that bounces, on anything.
void lent_shot_touch(A& q) {
  const int32_t me = q.self();
  const int32_t other = q.other();
  const int32_t owner = q.i(me, q.L.f.owner);
  if (other == owner) return;
  const Vec3 harm = q.v(me, f_lent_life0);
  const bool body = q.f(other, q.L.f.takedamage) != 0;
  if (!body && q.f(me, q.L.f.movetype) == kMovetypeBounce) {
    q.sound(me, kChanVoice, q.s(s_weapons_bounce_wav), 1, kAttnNorm);
    return;
  }
  if (body) hurts(q, other, me, owner, harm.x, q.s(harm.y > 0 ? s_blown_apart : s_hit), harm.z);
  if (harm.y > 0) {
    lent_shot_bursts(q);
    return;
  }
  const int32_t noise = q.i(me, q.L.f.noise);
  if (!q.is(noise, "")) q.sound(body ? other : me, kChanBody, noise, 1, kAttnNorm);
  q.remove(me);
}

// A spirit comes round after its foe until it is spent or he is dead.
void lent_spirit_turns(A& q) {
  const int32_t me = q.self();
  const int32_t foe = q.i(me, q.L.f.enemy);
  if ((q.time() >= q.f(me, f_attack_finished)) | (q.f(foe, q.L.f.health) <= 0)) {
    if (q.v(me, f_lent_life0).y > 0)
      lent_shot_bursts(q);
    else
      q.remove(me);
    return;
  }
  const Vec3 was = q.v(me, q.L.f.velocity);
  const Vec3 to = q.normalize(eye_of(q, foe) - q.v(me, q.L.f.origin));
  q.set_v(me, q.L.f.velocity, q.normalize(q.normalize(was) + to * kSpiritTurns) * q.vlen(was));
  q.set_v(me, q.L.f.angles, q.vectoangles(q.v(me, q.L.f.velocity)));
  q.set_f(me, q.L.f.nextthink, q.time() + gc::kLentThink);
}

}  // namespace shooters_edge::server::rules::campaign
