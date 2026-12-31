// QUAKE II'S MONSTERS' ATTACKS, ONE CODE FOR EVERY RULES THAT RUNS THEM: an attack begun and played
// out over its frames, which one is taken this frame, and what each shot, blow and leap of it does.
// Quake II's own rules (games/q2/server/q2_monsters_attack.cpp) and Quake's campaign wearing its
// monsters (games/q1/server/rules_campaign_q2_acts.cpp) both run it; each hands over its world as a
// host. The numbers are the roster's rows (q2_monster_kind.hpp), the decisions the mind's
// (q2_monster_mind.hpp).
//
// `m` is the monster's attack in hand, any type with `Q2Assault`'s fields (Quake II's rules keep
// them in the monster itself). The draws come in one order, a draw a statement, so a run repeats.
//
//   struct Host {
//     const roster::Kind& kind();       double now();  double roll();     // 0..1
//     float crandom();                  int skill();
//     sh::Vec3f at();  float yaw();     void face(float yaw, bool turns);  // its ideal, and turned
//     at once bool foe_lives();                 sh::Vec3f foe();                  // his origin
//     void foe_box(sh::Vec3f& lo, sh::Vec3f& hi);
//     sh::Vec3f mark(float lead);       // his eye, `lead` s along his motion
//     bool sees_foe();                  // nothing opaque between
//     bool line_to_foe();               // nothing a shot stops on, bodies aside
//     bool clear_shot();                // nothing at all, or him
//     float yaw_to(sh::Vec3f d);        sh::ViewAxes axes(float yaw);     // level
//     sh::Vec3f muzzle(const Attack&, int n, int barrel);
//     sh::Vec3f lob_from(sh::Vec3f from);                                 // where a lob aims from
//     void flash(const Attack&, int n, int barrel, sh::Vec3f to);         // its light and its
//     sound void cry(const char* sound);      float spread_kept(); void
//     bolt|grenade|rocket|bullet|ball(const Attack&, sh::Vec3f from, sh::Vec3f dir); void
//     rail(const Attack&, sh::Vec3f from, sh::Vec3f to); void volley_done(const Attack&);  // a
//     shotgun's pellets are all away void hurt(int points, sh::Vec3f dir);  void push(sh::Vec3f);
//     // him void stop_and_push(sh::Vec3f);    // his own speed gone first void line(sh::Vec3f
//     from, sh::Vec3f to);                            // a tongue drawn sh::Vec3f mouth(); void
//     lift();                      // one unit off the ground void sparks(sh::Vec3f at); void
//     leap(sh::Vec3f velocity); void beam(const Attack&, int i);  // a laser's
//     // What a mission pack changes; a host with none answers false, 0, the attack itself:
//     bool own_shot(const Attack&, sh::Vec3f from);  void begins(const Attack&);
//     double again_more();              int checked(int i, q2_mind::Range r);
//     bool calls_instead(bool melee);   bool own_choice(bool melee, float dist);
//     bool always_fires();              bool holds_ground();
//     void held_fire(q2_mind::Range r);                                   // it might have, and did
//     not
//   };
//
// ge:summary Quake II's monsters' attacks as one code over a host: timeline, choice, shots, blows
// ge:keywords q2_acts monster-assault monster-attack attack-timing choose-attack one-path remix
// ge:keywords host
// ge:keywords cr_monsters burst rockets drain tongue leap gun-swing
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_monster_attacks_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <cmath>
#include <cstdint>
#include <string_view>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kind.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_mind.hpp"
#include "shooters_edge/games/q2/defs/q2_whole_aim.hpp"

namespace ge::classic::q2_acts {

namespace sh = ge::shooter;

using roster::Attack;
using roster::Fire;
using roster::Kind;

inline constexpr double kStep = 0.1;     // s a frame of theirs
inline constexpr double kSlack = 0.001;  // s a time may fall short and still be due
inline constexpr float kFar = 8192;      // how far an aim is spread at
inline constexpr float kTan30 = 0.57735f;
inline constexpr float kDrainReach = 256, kTongueReach = 512;

// The attack in hand.
struct Q2Assault {
  int attack = 0;                                       // 0 and 1 the blows, 2 to 4 the ranged ones
  int burst_frame = 0;                                  // frames of the loop shown
  int loops = 0;                                        // loops after the first
  bool aimed = false;                                   // the rail's aim is taken (`aim_at`)
  bool struck = false;                                  // a blow of it landed
  double fire_at = 0, burst_until = 0, busy_until = 0;  // s
  double attack_finished = 0;                           // no ranged attack before this
  sh::Vec3f aim_at{};
};

constexpr const Attack& attack_at(const Kind& k, int i) {
  return i < 2 ? k.melee[i] : k.missile[i - 2];
}

// A time of the notes, in frames of 0.1 s.
constexpr int frames(float seconds) {
  const int n = static_cast<int>(seconds * 10 + 0.01f);
  return n < 1 ? 1 : n;
}

// ---- The timeline ----

// Attack `i` begun: its shots fall on the next frames.
template <class M, class H>
void begin(M& m, H& h, int i) {
  const Attack& a = attack_at(h.kind(), i);
  m.attack = i;
  m.burst_frame = 0;
  m.loops = 0;
  m.aimed = false;
  m.struck = false;
  if (a.cry != nullptr) h.cry(a.cry);
  m.fire_at = h.now() + static_cast<double>(a.windup);
  h.begins(a);
  double hold = 0.1;
  double rest = static_cast<double>(a.recover);
  if (a.every > 0) {  // the loop's frames and no more: a round on each of eight is eight
    hold = static_cast<double>(frames(a.loop) - 1) * kStep;
    rest += kStep;
  } else if (a.fire == Fire::burst || (a.fire == Fire::laser && a.burst_max > 0))
    hold = a.burst_min + h.roll() * static_cast<double>(a.burst_max - a.burst_min);
  else if (a.fire == Fire::rockets)
    hold = 0.2 * (a.count - 1) + 0.1;
  else if (a.fire == Fire::drain)
    hold = 1;
  m.burst_until = m.fire_at + hold;
  m.busy_until = m.burst_until + rest;
  if (a.fire == Fire::leap) m.busy_until = m.fire_at + 3;  // until it lands
  if (a.fire == Fire::rail && a.remember >= a.windup) {    // the aim taken now
    m.aim_at = h.mark(0);
    m.aimed = true;
  }
}

// Whether the attack in hand goes on for another loop.
template <class M, class H>
bool goes_on(const M& m, H& h, const Attack& a) {
  if (a.again <= 0 || (a.again_max > 0 && m.loops >= a.again_max)) return false;  // no traces
  q2_mind::Loop l;
  l.loops = m.loops;
  l.skill = h.skill();
  l.foe_alive = h.foe_lives();
  if (l.foe_alive) {
    l.blow = m.attack < 2;
    l.range = q2_mind::range_of(sh::length(h.foe() - h.at()));
    l.mutant = h.kind().test == roster::Test::mutant;
    l.clear = !l.blow && l.skill >= a.again_skill && h.sees_foe();
    l.extra = h.again_more();
  }
  return q2_mind::goes_on(a, l, [&] { return h.roll(); });
}

// ---- The shots ----

// The axes from `from` to `to` cut to whole degrees, as the game cuts a shot before it spreads it:
// the host's own way where it has one (a rules package links no sine).
template <class H>
auto whole_axes([[maybe_unused]] H& h, sh::Vec3f from, sh::Vec3f to) {
  if constexpr (requires { h.turned(from, to); })
    return h.turned(from, to);
  else
    return q2_whole_axes(from, to);
}

// A shot from `from` at `target`, spread `across` and `up` at 8192 about its aim cut to whole
// degrees; with no spread it goes straight at the target.
template <class H>
sh::Vec3f spread(H& h, float across, float up, sh::Vec3f from, sh::Vec3f target) {
  sh::Vec3f dir = target - from;
  sh::normalize(dir);
  if (across == 0 && up == 0) return dir;
  const auto ax = whole_axes(h, from, target);
  const float right = h.crandom() * across;  // the draws in a fixed order: one a statement
  const float above = h.crandom() * up;
  const sh::Vec3f end = from + ax.forward * kFar + ax.right * right + ax.up * above;
  sh::Vec3f out = end - from;
  sh::normalize(out);
  return out;
}

// The point a shot is aimed at: his eye by the attack's lead, spread first by a soldier's own aim.
template <class H>
sh::Vec3f aim_point(H& h, const Attack& a, sh::Vec3f from) {
  const sh::Vec3f t = h.mark(a.lead);
  if (a.aim_h == 0 && a.aim_v == 0) return t;
  const float keep = h.spread_kept();
  return from + spread(h, a.aim_h * keep, a.aim_v * keep, from, t) * kFar;
}
template <class H>
sh::Vec3f aim(H& h, const Attack& a, sh::Vec3f from) {
  return spread(h, a.h, a.v, from, aim_point(h, a, from));
}

template <class H>
int points(H& h, const Attack& a) {
  return a.damage + static_cast<int>(h.roll() * (a.damage_max - a.damage + 1));
}

// A blow within 80, origin to origin, by a clear line: its points and its kick, straight to his
// speed (negative pulls). True when it landed.
template <class H>
bool blow(H& h, const Attack& a) {
  sh::Vec3f dir = h.foe() - h.at();
  if (sh::length(dir) > q2_mind::kMelee) return false;  // swung at the air
  if (!h.sees_foe()) return false;
  const int dmg = points(h, a);
  sh::normalize(dir);
  h.hurt(dmg, dir);
  if (a.kick != 0) h.push(dir * static_cast<float>(a.kick));
  return true;
}

// Whether `d` is within `reach` and 30 degrees of level.
inline bool in_tongue(sh::Vec3f d, float reach) {
  const float flat = sh::length(sh::Vec3f{d.x, d.y, 0});
  return sh::length(d) <= reach && std::abs(d.z) <= kTan30 * flat;
}

// The brain's tongue: from 24 ahead and 16 up at his origin (else the top of his box less 8, else
// its bottom plus 8), by a clear line that meets him: drawn, its points, and his speed made a pull
// toward the brain (`kick` negative).
template <class H>
void tongue(H& h, const Attack& a) {
  const sh::Vec3f fwd = h.axes(h.yaw()).forward;
  const sh::Vec3f from = h.at() + fwd * 24.0f + sh::Vec3f{0, 0, 16};
  sh::Vec3f lo, hi;
  h.foe_box(lo, hi);
  const sh::Vec3f at = h.foe();
  const bool fits = in_tongue(at - from, kTongueReach) ||
                    in_tongue(at + sh::Vec3f{0, 0, hi.z - 8} - from, kTongueReach) ||
                    in_tongue(at + sh::Vec3f{0, 0, lo.z + 8} - from, kTongueReach);
  if (!fits || !h.line_to_foe()) return;
  h.cry("brain/brnatck3.wav");
  h.line(from, at);
  h.hurt(a.damage, {});
  h.stop_and_push(fwd * static_cast<float>(a.kick));
  h.lift();
}

// One frame's shots of attack `a`, `n` the shot's number in its loop.
template <class M, class H>
void shoot(M& m, H& h, const Attack& a, int n) {
  if (!h.foe_lives()) return;
  h.face(h.yaw_to(h.foe() - h.at()), a.fire != Fire::sweep && (!a.swung || n == 0));
  if (m.loops > 0 && a.again_loop > 0) n++;  // a later loop starts past the first shot
  // The barrels that fire together: two guns, a rack of rockets.
  const bool rack = a.fire == Fire::rockets && a.every > 0;  // on a loop: all at once
  const int barrels = a.fire == Fire::guns || rack ? a.count : 1;
  for (int i = 0; i < barrels; i++) h.flash(a, n, i, h.foe());
  const sh::Vec3f from = h.muzzle(a, n, 0);
  if (h.own_shot(a, from)) return;
  switch (a.fire) {
    case Fire::bolt:
      for (int i = 0; i < a.count; i++) h.bolt(a, from, aim(h, a, from));
      return;
    case Fire::grenade:
      h.grenade(a, from, a.level ? h.axes(h.yaw()).forward : aim(h, a, h.lob_from(from)));
      return;
    case Fire::rockets:
      for (int i = 0; i < barrels; i++) {
        const sh::Vec3f at = h.muzzle(a, n, i);
        h.rocket(a, at, aim(h, a, at));
      }
      return;
    case Fire::pellets: {
      const sh::Vec3f to = aim_point(h, a, from);  // one aim, each pellet spread about it
      for (int i = 0; i < a.count; i++) h.bullet(a, from, spread(h, a.h, a.v, from, to));
      h.volley_done(a);
      return;
    }
    case Fire::burst:
    case Fire::guns:
      for (int i = 0; i < barrels; i++) {
        const sh::Vec3f at = h.muzzle(a, n, i);
        sh::Vec3f to = aim_point(h, a, at);
        if (a.swung) {  // his height, the swing's own way
          const sh::Vec3f d = to - at;
          const float level = sh::length(sh::Vec3f{d.x, d.y, 0});
          to = at + h.axes(h.yaw() + roster::gun_swing(n)).forward * level + sh::Vec3f{0, 0, d.z};
        }
        h.bullet(a, at, spread(h, a.h, a.v, at, to));
      }
      h.volley_done(a);
      return;
    case Fire::drain:  // a tongue that holds while the line is clear
      if (!h.line_to_foe() || !in_tongue(h.foe() - from, kDrainReach)) return;
      h.line(h.mouth(), h.foe());
      h.hurt(m.burst_frame == 0 ? a.damage : a.damage_max, {});
      return;
    case Fire::club:
      if (blow(h, a)) m.struck = true;
      return;
    case Fire::zap: {  // wherever he is
      const int dmg = points(h, a);
      h.sparks(h.at() + h.axes(h.yaw()).forward * 18.5f);
      h.hurt(dmg, {});
      return;
    }
    case Fire::rail:
      if (!m.aimed) m.aim_at = h.mark(0);
      h.rail(a, from, m.aim_at);
      return;
    case Fire::bfg:
      h.ball(a, from, aim(h, a, from));
      return;
    case Fire::sweep: {  // from 80 to one side to 0, then from 70 to the other side to 0
      const float offset = n < 9 ? 80.0f - 10.0f * static_cast<float>(n)
                                 : -70.0f + 10.0f * static_cast<float>(n - 9);
      sh::Vec3f d = h.mark(0) - from;
      const float level = sh::length(sh::Vec3f{d.x, d.y, 0});
      const sh::Vec3f across = h.axes(h.yaw() + offset).forward * level;
      d = sh::Vec3f{across.x, across.y, d.z};
      sh::normalize(d);
      h.bolt(a, from, d);
      return;
    }
    case Fire::leap:  // off the ground at him
      h.leap(h.axes(h.yaw()).forward * a.speed + sh::Vec3f{0, 0, a.rise});
      m.struck = false;
      return;
    case Fire::laser:
      for (int i = 0; i < a.count; i++) h.beam(a, i);
      return;
    case Fire::tongue:
      tongue(h, a);
      return;
    case Fire::none:
      return;
  }
}

// The attack in progress, one frame of it.
template <class M, class H>
void step(M& m, H& h) {
  const Attack& a = attack_at(h.kind(), m.attack);
  const double now = h.now();
  if (a.fire == Fire::rail && !m.aimed && h.foe_lives() &&
      now + kSlack >= m.fire_at - static_cast<double>(a.remember)) {
    m.aim_at = h.mark(0);
    m.aimed = true;
  }
  if (now + kSlack < m.fire_at || now > m.burst_until + kSlack) return;
  const auto last = [&] { return now + kStep > m.burst_until + kSlack; };
  if (a.every > 0) {
    const bool later = m.loops > 0;
    const int every = frames(later && a.again_every > 0 ? a.again_every : a.every);
    const int n = m.burst_frame;
    if (n % every == 0 && (a.shots == 0 || n / every < a.shots)) shoot(m, h, a, n / every);
    m.burst_frame++;
    if (last() && goes_on(m, h, a)) {
      m.loops++;
      const int more = frames(a.again_loop > 0 ? a.again_loop : a.loop);
      m.burst_frame = 0;
      m.fire_at = m.burst_until + kStep;
      m.burst_until += static_cast<double>(more) * kStep;
      m.busy_until = m.burst_until + static_cast<double>(a.recover);
    }
  } else {
    const bool every_frame =
        a.fire == Fire::burst || a.fire == Fire::drain || a.fire == Fire::laser;
    const bool volley = a.fire == Fire::rockets && m.burst_frame % 2 == 0;
    if (m.burst_frame == 0 || every_frame || volley) shoot(m, h, a, m.burst_frame);
    m.burst_frame++;
  }
  // A blow that landed and is followed by another (the brain's grab, then its claws).
  if (m.attack < 2 && a.follow >= 0 && m.struck && h.skill() >= 1 && last()) begin(m, h, a.follow);
}

// ---- Ducking and dying ----

// A dodge's duck between two thinks.
struct Q2Ducking {
  int duck_frame = -1;      // the duck's frame, -1 none
  bool duck_fresh = false;  // new this think (a held one is shown again, still)
  bool duck_shoot = false;  // the soldiers' duck that fires
  bool ducked = false;      // the box is down
  double duck_hold = 0;     // s: held low until
};

// One think of the duck `d` in hand by a monster that looks like `looks`: what its frame does when
// new, then the next. False once it is done. `u` is the duck kept (`Q2Ducking`'s fields), `m` the
// attack. The host turns (`turn_to_foe`), walks (`walk`), takes its box down and up (`duck_box`)
// and says how long it stays low by the clock and the hold it had (`duck_low`).
template <class U, class M, class H>
bool duck(U& u, M& m, H& h, const roster::Duck& d, std::string_view looks) {
  const int f = u.duck_frame;
  if (u.duck_shoot && h.foe_lives()) h.turn_to_foe();
  if (u.duck_fresh) {
    const float walk = static_cast<float>(d.steps[f]) * d.scale;
    if (walk != 0) h.walk(walk);
    if (f == d.down) {
      const bool was = u.ducked;
      if (!was) {
        u.ducked = true;
        h.duck_box(true);
        if (looks != "monster_brain") u.duck_hold = h.duck_low(u.duck_hold);  // the brain's is set
      }
      if (u.duck_shoot && h.has_foe()) shoot(m, h, attack_at(h.kind(), 2), 0);
      if (!was && looks == "monster_gunner" && h.skill() >= 2 && h.roll() > 0.5) {
        const Attack& lob = attack_at(h.kind(), 3);  // a grenade straight ahead, unaimed
        const sh::Vec3f ahead = h.axes(h.yaw()).forward;
        const sh::Vec3f from = h.muzzle(lob, 3, 0);
        h.flash(lob, 3, 0, from + ahead);
        h.grenade(lob, from, ahead);
      }
    }
    if (f == d.up && u.ducked) {
      u.ducked = false;
      h.duck_box(false);
    }
  }
  const int next = q2_mind::duck_next(d, f, u.duck_shoot, h.now(), u.duck_hold);
  u.duck_fresh = next != f;  // held low: shown again, still
  u.duck_frame = next;
  return next >= 0;
}

// What a monster that looks like `looks` fires as it falls, at `frame` of the death run from `run`
// (q2_mind::dying_shot): a soldier's two shots straight along its facing, a trooper's burst thrown
// up and aside; aimed at nobody, with the gun's own spread.
template <class H>
void dying(H& h, std::string_view looks, int run, int frame) {
  const q2_mind::DyingShot shot = q2_mind::dying_shot(looks, run, frame);
  if (!shot.fires) return;
  const Attack& a = h.kind().missile[0];
  const sh::Vec3f from = h.muzzle(a, shot.n, 0);
  const sh::Vec3f along = h.along(-shot.aim.up, h.yaw() - shot.aim.right);
  const sh::Vec3f to = from + along * kFar;
  h.flash(a, shot.n, 0, to);
  if (a.fire == Fire::bolt) {
    h.bolt(a, from, along);
    return;
  }
  const int rounds = a.fire == Fire::pellets ? a.count : 1;
  for (int i = 0; i < rounds; i++) h.bullet(a, from, spread(h, a.h, a.v, from, to));
}

// ---- The choice ----

// The mutant's leap test: the heights overlap and he is 100 or more away (then one time in ten).
template <class H>
bool leaps(H& h) {
  const Kind& k = h.kind();
  const sh::Vec3f at = h.foe();
  sh::Vec3f lo, hi;
  h.foe_box(lo, hi);
  const sh::Vec3f d{at.x - h.at().x, at.y - h.at().y, 0};
  return q2_mind::leap_test(h.at().z + k.mins.z, h.at().z + k.maxs.z, at.z + lo.z, hi.z - lo.z,
                            sh::length(d), [&] { return h.roll(); });
}

// The attack taken this frame, if any, by one that faces a foe it has a clear shot at.
template <class M, class H>
void choose(M& m, H& h) {
  using q2_mind::Range;
  const Kind& k = h.kind();
  const auto roll = [&] { return h.roll(); };
  const sh::Vec3f d = h.foe() - h.at();
  const float dist = sh::length(d);
  const Range r = q2_mind::range_of(dist);
  const bool melee = r == Range::melee;
  const bool has_missile = k.missile[0].fire != Fire::none;
  const bool has_melee = k.melee[0].fire != Fire::none;
  if (h.own_choice(melee, dist)) return;
  if (k.test == roster::Test::mutant) {  // claws, else a leap when the heights overlap
    if (melee)
      begin(m, h, 0);
    else if (leaps(h))
      begin(m, h, 2);
    return;
  }
  if (melee) {
    if (q2_mind::blow_skipped(k.test, h.skill(), roll)) return;
    if (has_melee) {
      begin(m, h, q2_mind::pick_blow(k, roll));
      return;
    }
    if (has_missile) {  // no blow: the ranged attack, always
      const int i = h.checked(q2_mind::pick_ranged(k, dist, roll), r);
      if (i >= 0 && dist >= attack_at(k, i).closest) begin(m, h, i);
      return;
    }
  }
  if (!has_missile || r == Range::far || h.now() + kSlack < m.attack_finished) return;
  const double chance =
      h.always_fires() ? 1 : q2_mind::attack_chance(k.test, h.holds_ground(), r, h.skill());
  if (h.roll() >= chance) {
    h.held_fire(r);
    return;
  }
  const int i = q2_mind::pick_ranged(k, dist, roll);
  m.attack_finished = h.now() + q2_mind::kRefire * h.roll();
  if (dist < attack_at(k, i).closest) return;  // too near for it: keeps closing
  if (h.calls_instead(melee)) return;
  const int taken = h.checked(i, r);
  if (taken >= 0) begin(m, h, taken);
}

}  // namespace ge::classic::q2_acts
