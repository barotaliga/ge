// A STREAM OF FIRE in the classic rules (classic remix's `cr_items`: another game's flamethrower in
// one of Quake's slots, profiles/lent_remix.hpp): a slot whose row fires `flame` throws the shooter
// module's fire (genres/shooter/flame_stream.hpp), and this file is what that fire does to Quake's
// bodies. Quake has no such weapon of its own and no setting that gives it one.
//
// - **The row's words**: ammunition a flame (2), seconds between flames (3), harm a touch (5), the
//   fire's width at its end as a share of its reach (6), its reach (7), how long it burns (8), and
//   what a burning body loses each half second (9).
// - **A flame** is an entity with no model, so nothing of it is sent: it flies by the shared law
//   from the moment it was lit, stops and turns at walls and doors, passes through bodies (fire
//   wraps whom it meets), and goes out in water. The clients throw the same fire themselves, from
//   the nozzle each lit flame tells them (`ge_flame`: a line from the nozzle to where the fire
//   would end in the open).
// - **A scorch** is an entity beside each body the fire has touched: when it can be touched again
//   (ten times a second at most, however many flames are on it), how hot it is, who burnt it last
//   and how long it burns. Half a second in the fire sets a body alight; then it burns three
//   seconds from the last touch. Water puts it out.
// - Fire has no push, and its holder is spared all but the flames that come right back at him.
//
// ge:summary The classic rules' flamethrower: thrown fire, whom it touches, heat and burning
// ge:keywords flamethrower flame fire burning scorch ignite heat remix cr_items
// ge:keywords flame_weapon_frame flame_flies scorch_burns ge_flame ge_burning
// ge:skill progs shooter
// ge:test tests/shooters_edge_q1_flamethrower_test.cpp
#include <cstdint>

#include "shooter/flame_reach.hpp"
#include "shooter/flame_stream.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q1/server/rules_variant.hpp"

namespace shooters_edge::server::rules::SE_RULES_NS {

namespace {

namespace sh = ge::shooter;

constexpr sh::FlameTouch kTouch;
constexpr sh::HeatRule kHeat{.warms = 5, .cools = 2.5f, .lights = 20};
constexpr float kBurns = 3;          // s alight after the last touch
constexpr float kBurnEvery = 0.5f;   // s between two harms of being alight
constexpr float kScorchStep = 0.1f;  // s
constexpr float kNextFrame = 0.01f;
constexpr float kRoarEvery = 0.6f;  // s between two fire sounds
constexpr float kNozzleAhead = 16, kNozzleBeside = 6, kNozzleBelow = 8;  // from the eye
constexpr float kMiddleSlack = 32;  // a walk by middles asks this much wider than the fire

// What a flame's and a scorch's fields hold.
constexpr Fd kFlameLit = f_spawn_time, kFlameNow = f_delay, kFlameReach = f_height,
             kFlameLife = f_wait, kFlameWide = f_lip, kFlameHurts = f_dmg, kFlameBurns = f_state;
constexpr Fd kHeatNow = f_height, kHeatAt = f_delay, kNextTouch = f_wait, kAlightUntil = f_state,
             kNextHarm = f_speed;

sh::Vec3f kit(Vec3 v) { return {v.x, v.y, v.z}; }
Vec3 own(sh::Vec3f v) { return {v.x, v.y, v.z}; }

Vec3 middle(A& q, int32_t e) { return (q.v(e, q.L.f.absmin) + q.v(e, q.L.f.absmax)) * 0.5f; }

bool wet(A& q, Vec3 at) {
  const float c = q.pointcontents(at);
  return (c <= kContentWater) & (c >= kContentLava);
}

int32_t think_only(A& q, int32_t name, int32_t think, float wait) {
  const int32_t e = q.spawn();
  q.set_i(e, q.L.f.classname, name);
  q.set_f(e, q.L.f.movetype, kMovetypeNone);
  q.set_f(e, q.L.f.solid, kSolidNot);
  q.set_i(e, q.L.f.think, think);
  q.set_f(e, q.L.f.nextthink, q.time() + wait);
  return e;
}

int32_t scorch_of(A& q, int32_t body) {
  int32_t e = q.find(q.world(), q.L.f.classname, q.s(s_scorch));
  while ((e != 0) && (q.i(e, q.L.f.enemy) != body)) e = q.find(e, q.L.f.classname, q.s(s_scorch));
  return e;
}

// `holder`'s fire on `body`: harm if it is time, and heat until it burns by itself.
void touch(A& q, int32_t body, int32_t holder, float burns, float points) {
  int32_t s = scorch_of(q, body);
  if (s == 0) {
    s = think_only(q, q.s(s_scorch), q.fn(fn_scorch_burns), kScorchStep);
    q.set_i(s, q.L.f.enemy, body);
    q.set_f(s, f_dmg, burns);
  }
  const auto now = static_cast<double>(q.time());
  const auto next = static_cast<double>(q.f(s, kNextTouch));
  if (!sh::touch_due(next, now)) return;
  q.set_f(s, kNextTouch, static_cast<float>(sh::touched_until(next, now, kTouch.every)));
  q.set_i(s, q.L.f.owner, holder);
  sh::BodyHeat heat{q.f(s, kHeatNow), static_cast<double>(q.f(s, kHeatAt))};
  if (sh::warm_body(kHeat, heat, now)) {
    if (q.f(s, kAlightUntil) <= q.time()) q.set_f(s, kNextHarm, q.time() + kBurnEvery);
    q.set_f(s, kAlightUntil, q.time() + kBurns);
  }
  q.set_f(s, kHeatNow, heat.heat);
  q.set_f(s, kHeatAt, q.time());
  q.set_i(body, f_deathtype, q.s(s_burned));
  damage(q, body, q.world(), holder, points);
}

}  // namespace

// void() flame_flies: a flame's every frame: on by the shared law, then whoever it holds.
void flame_flies(A& q) {
  const int32_t me = q.self();
  const int32_t holder = q.i(me, q.L.f.owner);
  const sh::FlameLaw law =
      sh::flame_law(q.f(me, kFlameReach), q.f(me, kFlameLife), q.f(me, kFlameWide));
  sh::Flame f;
  f.at = kit(q.v(me, q.L.f.origin));
  f.way = kit(q.v(me, q.L.f.velocity));
  f.speed = sh::normalize(f.way);
  f.lit = static_cast<double>(q.f(me, kFlameLit));
  f.now = static_cast<double>(q.f(me, kFlameNow));
  sh::fly_flame(
      law, f, static_cast<double>(q.time()), 0, [&](sh::Vec3f from, sh::Vec3f to, float box) {
        q.traceline(own(from), own(to), 1, holder);
        const Vec3 normal = q.gv(q.L.g.trace_plane_normal);
        sh::FlameHit hit = sh::flame_stop(from, to, q.gf(q.L.g.trace_fraction), kit(normal), box);
        hit.solid = q.gf(q.L.g.trace_startsolid) != 0;
        hit.sky = (hit.share < 1) &&
                  (q.pointcontents(q.gv(q.L.g.trace_endpos) - normal * 2) == kContentSky);
        return hit;
      });
  const Vec3 at = own(f.at);
  if (sh::flame_over(law, f) || wet(q, at)) {
    q.remove(me);
    return;
  }
  q.setorigin(me, at);
  q.set_v(me, q.L.f.velocity, own(f.way * f.speed));
  q.set_f(me, kFlameNow, q.time());
  q.set_f(me, q.L.f.nextthink, q.time() + kNextFrame);
  const float width = sh::flame_width(law, f);
  const float burns = q.f(me, kFlameBurns);
  const float points = q.f(me, kFlameHurts);
  int32_t e = q.findradius(at, (width > kTouch.least ? width : kTouch.least) + kMiddleSlack);
  while (e != 0) {
    const int32_t next = q.i(e, q.L.f.chain);
    const Vec3 to = middle(q, e);
    if ((q.f(e, q.L.f.takedamage) != 0) && (q.f(e, q.L.f.health) > 0) &&
        sh::flame_holds(kTouch, width, f.at, kit(to), e == holder)) {
      q.traceline(at, to, 1, me);
      if ((q.gf(q.L.g.trace_fraction) >= 1) | (q.gi(q.L.g.trace_ent) == e))
        touch(q, e, holder, burns, points);
    }
    e = next;
  }
}

// void() scorch_burns: a touched body's own: alight, it loses a little each half second.
void scorch_burns(A& q) {
  const int32_t me = q.self();
  const int32_t body = q.i(me, q.L.f.enemy);
  const float now = q.time();
  const sh::BodyHeat heat{q.f(me, kHeatNow), static_cast<double>(q.f(me, kHeatAt))};
  const bool alight = now < q.f(me, kAlightUntil);
  const bool cold = !alight & (sh::heat_left(kHeat, heat, static_cast<double>(now)) <= 0);
  if ((q.f(body, q.L.f.takedamage) == 0) | (q.f(body, q.L.f.health) <= 0) | cold |
      (q.f(body, q.L.f.waterlevel) > 1)) {
    q.remove(me);
    return;
  }
  q.set_f(me, q.L.f.nextthink, now + kScorchStep);
  if (!alight) return;
  q.pointparticles(q.particleeffectnum(q.s(s_ge_burning)), middle(q, body), {0, 0, 0}, 1);
  if (now < q.f(me, kNextHarm)) return;
  q.set_f(me, kNextHarm, now + kBurnEvery);
  q.set_i(body, f_deathtype, q.s(s_burned));
  damage(q, body, q.world(), q.i(me, q.L.f.owner), q.f(me, f_dmg));
}

// One flame of `self`'s lit at `nozzle` along `way`, and the line that shows it to the clients.
void throw_flame(A& q, Vec3 nozzle, Vec3 way, const ThrownFlame& t) {
  const int32_t me = q.self();
  const sh::FlameLaw law = sh::flame_law(t.reach, t.life, t.wide);
  const sh::Flame lit = sh::light_flame(law, kit(nozzle), kit(way), kit(way), 1, 0);
  const int32_t f = think_only(q, q.s(s_flame), q.fn(fn_flame_flies), kNextFrame);
  q.set_i(f, q.L.f.owner, me);
  q.set_v(f, q.L.f.velocity, own(lit.way * lit.speed));
  q.set_f(f, kFlameLit, q.time());
  q.set_f(f, kFlameNow, q.time());
  q.set_f(f, kFlameReach, t.reach);
  q.set_f(f, kFlameLife, t.life);
  q.set_f(f, kFlameWide, t.wide);
  q.set_f(f, kFlameHurts, t.points);
  q.set_f(f, kFlameBurns, t.burns);
  q.setorigin(f, nozzle);
  q.trailparticles(me, q.particleeffectnum(q.s(s_ge_flame)), nozzle, nozzle + way * t.reach);
}

// Fires the held weapon when it is a flamethrower and ready with attack down; false for any other,
// and while there is nothing to fire.
bool flame_weapon_frame(A& q) {
  const int32_t me = q.self();
  if (q.f(me, q.L.f.button0) == 0) return false;
  if ((q.time() < q.f(me, f_attack_finished)) | (q.f(me, q.L.f.deadflag) != kDeadNo)) return false;
  const float w = q.f(me, q.L.f.weapon);
  if (!q.is(weapon_word(q, w, 0), "flame")) return false;
  const float cost = weapon_number(q, w, 2);
  if (ammo_for(q, w) < cost) {
    weapon_select_best(q);
    return true;
  }
  const float every = weapon_number(q, w, 3);
  // Held, a flame that waited for its frame gives the wait back to the next.
  const float due = q.f(me, f_attack_finished);
  const bool runs = (q.f(me, f_run_of) == w) & (q.time() - due < every);
  q.set_f(me, f_attack_finished, (runs ? due : q.time()) + every);
  q.set_f(me, f_run_of, w);
  const Vec3 eye = q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs);
  if (wet(q, eye)) return true;  // no fire under water
  q.set_f(me, f_show_hostile, q.time() + 1);
  ammo_spend(q, w, cost);
  quake_fire_frames(q, kWArc, quake_rules(q));
  if (q.time() >= q.f(me, f_beam_next)) {
    const int32_t roar = weapon_word(q, w, 11);
    if (!q.is(roar, "-")) q.sound(me, kChanWeapon, roar, 1, kAttnNorm);
    q.set_f(me, f_beam_next, q.time() + kRoarEvery);
  }
  q.makevectors(q.v(me, q.L.f.v_angle));
  const Vec3 way = q.v_forward();
  const Vec3 side = q.v_right() * kNozzleBeside - q.v_up() * kNozzleBelow;
  const float reach = weapon_number(q, w, 7);
  const float life = weapon_number(q, w, 8);
  const float wide = weapon_number(q, w, 6) * reach;
  const float points = weapon_number(q, w, 5);
  // The nozzle, short of a wall the gun is held against.
  Vec3 nozzle = eye + way * kNozzleAhead + side;
  q.traceline(eye, nozzle, 1, me);
  if (q.gf(q.L.g.trace_fraction) < 1) nozzle = eye;
  throw_flame(q, nozzle, way, {reach, life, wide, points, weapon_number(q, w, 9)});
  weapon_show(q);
  if (ammo_for(q, w) < cost) weapon_select_best(q);
  return true;
}

}  // namespace shooters_edge::server::rules::SE_RULES_NS
