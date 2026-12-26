// A LENT MONSTER PLAYED (lent_monsters.hpp), one think every 0.1 s: what it is doing carried on,
// its attack's strikes let go on time, its frames shown, and its mind asked when it is done. The
// same for every game that runs one, so Quake's campaign and Quake II's rules differ only in how a
// body moves, sees and strikes. Each hands that over as `Body`:
//
//   struct Body {
//     float now();                     // the game's clock, s
//     LentRoll roll();
//     bool sense(LentSense& s);        // health, skill, dist, rise, turned, watched, sees, clear,
//                                      // foe_fired filled in; false when it has no foe left
//     void face(float degrees);        // turns toward its foe, so far at most
//     bool go(float step);             // a step toward him, or to where he was last seen
//     bool aside(float step, int side);  // across the line to him; false when blocked
//     bool back(float step);
//     LentCover hide(float step);      // a step toward the nearest place he cannot see
//     void show(int frame);
//     void say(std::string_view sound);  // on its voice
//     void strike(const LentAttack& a, int shot, float spread, float harm);
//   };
//
//   ge::classic::lent_wakes(k, life, body.now(), health);  // it found a foe
//   if (!ge::classic::lent_think(k, life, body)) ...       // no foe left: the game's own idling
//
// A mind that only ever names an attack out of its reach would stand still for good, so an attack
// that can't be taken (`lent_can`) is a hunt instead.
//
// `LentLife` is all it keeps: floats alone, which a game stores and saves as it likes
// (`lent_numbers`).
//
// ge:summary One think of a lent monster: attack timeline, frames, minds asked, default minds
// ge:keywords lent-monsters lent_think lent-life lent-body cr_monsters default-mind attack-timeline
// ge:keywords lent_struck lent_notices lent_wakes flinch lent_hides cover lent_stream lent_points
// ge:skill classic shooter
// ge:test tests/shooters_edge_lent_monsters_test.cpp
#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "shooters_edge/classic/lent_monsters.hpp"

namespace ge::classic {

inline constexpr float kLentThink = 0.1f;  // s from one think to the next, and a frame's time

// What it is in the middle of, as `LentLife::doing` holds it: a `LentDo`, or one of these.
inline constexpr float kLentNothing = -1, kLentFlinch = 100;

struct LentLife {
  LentMemory memory;
  float doing = kLentNothing;
  float until = 0;  // when it is asked again, or the flinch or the attack is over
  float run = 0;    // the run shown, and since when
  float run_from = 0;
  float attack = 0;  // the attack it is in
  float next_strike = 0;
  float strikes = 0;  // left
  float struck = 0;   // done
  float spread = 0;   // this attack's
  float harm = 1;
  float speed = 0;  // of its walk, hide or side step, units a second
  float side = 1;
  float awake_at = 0;
  float seen_at = 0;
  float rested_at = 0;
  float health_seen = 0;  // as it last decided
  float last_attack = -1;
  float may_flinch_at = 0;
  float rises = 0;  // times it has got up
  float ended = 0;  // 1 arrived, 2 blocked: how its last choice ended
};
inline constexpr size_t kLentNumbers = sizeof(LentLife) / sizeof(float);
static_assert(sizeof(LentLife) == kLentNumbers * sizeof(float));
using LentNumbers = std::array<float, kLentNumbers>;
constexpr LentNumbers lent_numbers(const LentLife& l) { return std::bit_cast<LentNumbers>(l); }
constexpr LentLife lent_life(const LentNumbers& n) { return std::bit_cast<LentLife>(n); }

// How a step toward cover went.
enum class LentCover : uint8_t { going, there, none };

// How far a yaw is from another, 0 to 180.
inline float lent_apart(float a, float b) {
  const float d = std::fabs(a - b);
  const float r = d - 360 * std::floor(d / 360);
  return r > 180 ? 360 - r : r;
}

// A step of `step` units toward the nearest place its foe cannot see, of 16 ways and 3 distances,
// that it can walk straight to: the one it goes for already while that still hides it. A body has
//
//   V at(); V spot(); void goes_for(V);    // where it stands, and the place it hides in
//   V ahead(float yaw);                    // a unit along
//   bool hidden(V p);                      // he can't see a place its eye would be at
//   bool open(V p);                        // nothing in the way of a walk there
//   bool walks_to(V p, float step);        // turns that way, and goes; false when blocked
inline constexpr float kLentCoverNear = 400;  // a hiding place farther off is an old one
template <class Body>
LentCover lent_hides(const Body& b, float step) {
  const auto from = b.at();
  auto spot = b.spot();
  const auto flat = [&] {
    const float x = spot.x - from.x, y = spot.y - from.y;
    return std::sqrt(x * x + y * y);
  };
  if (flat() > kLentCoverNear || !b.hidden(spot)) {  // none yet, or he sees into it now
    bool found = false;
    for (const float r : {96.0f, 192.0f, 320.0f})
      for (int i = 0; i < 16 && !found; i++) {
        const auto p = from + b.ahead(22.5f * static_cast<float>(i)) * r;
        if (!b.hidden(p) || !b.open(p)) continue;
        spot = p;
        found = true;
      }
    if (!found) return LentCover::none;
    b.goes_for(spot);
  }
  if (flat() <= step) return LentCover::there;
  return b.walks_to(spot, step) ? LentCover::going : LentCover::none;
}

// One strike's points: its row's, or anywhere from that to the row's most. Draws either way.
inline float lent_points(const LentAttack& a, const LentRoll& roll) {
  const float r = roll.next();
  return a.damage_most > a.damage ? a.damage + r * (a.damage_most - a.damage) : a.damage;
}

// A stream of fire, with what its row leaves out: units it burns, s a flame lives, and its width at
// the end as a share of its reach (the row's `spread`).
struct LentStream {
  float reach = 400, life_s = 0.8f, wide = 0.2f;
};
inline LentStream lent_stream(const LentAttack& a) {
  LentStream s;
  if (a.reach > 0) s.reach = a.reach;
  if (a.spread > 0) s.wide = a.spread;
  return s;
}

// How far a spirit comes round toward its foe a think.
inline constexpr float kLentSpiritTurns = 0.35f;

// The run it dies by, or lies down by.
inline int lent_death_run(const LentMonster& k, const LentRoll& roll) {
  return k.first_death + std::min(k.deaths - 1, int(roll.next() * float(k.deaths)));
}

// One of three sounds, by one draw; those left empty never chosen.
inline std::string_view lent_one_of(const std::array<std::string_view, 3>& of,
                                    const LentRoll& roll) {
  size_t n = 0;
  while (n < of.size() && !of[n].empty()) ++n;
  return n == 0 ? std::string_view() : of[std::min(n - 1, size_t(roll.next() * float(n)))];
}

// Every sound of a row handed to `sound`, every model that flies to `model`: what a map loads.
template <class Sound, class Model>
void lent_each_word(const LentMonster& k, Sound&& sound, Model&& model) {
  const auto say = [&sound](std::string_view s) {
    if (!s.empty()) sound(s);
  };
  for (const auto& set : {k.sight, k.idle, k.pain, k.death})
    for (const std::string_view s : set) say(s);
  say(k.gibbed);
  for (const std::string_view s : k.cries) say(s);
  for (const LentAttack& a : k.attacks) {
    for (const std::string_view s : {a.start_sound, a.fire_sound, a.land_sound, a.blast_sound})
      say(s);
    if (!a.missile.empty()) model(a.missile);
  }
}

// Whether attack `i` can be taken now: a clear shot, facing him within 45 degrees, in its reach.
inline bool lent_can(const LentMonster& k, const LentSense& s, int i) {
  if (i < 0 || size_t(i) >= k.attacks.size()) return false;
  const LentAttack& a = k.attacks[size_t(i)];
  return s.clear && s.turned <= 45 && s.dist >= a.nearest && (a.reach <= 0 || s.dist <= a.reach);
}

// THE DEFAULT MIND: the first attack in reach that is a blow, else one of the others at even odds,
// a second's rest or so between them; hurt badly it hides now and then; too near
// for any attack it backs off; else it closes in.
inline LentChoice lent_usual_mind(const LentMonster& k, const LentSense& s, LentMemory&,
                                  const LentRoll& roll) {
  LentChoice c;
  if (!s.sees) return c;
  int able[8], n = 0;
  for (size_t i = 0; i < k.attacks.size() && n < 8; ++i) {
    if (!lent_can(k, s, int(i))) continue;
    const LentStrike strike = k.attacks[i].strike;
    if (strike == LentStrike::blow) {
      c.what = LentDo::attack;
      c.attack = int16_t(i);
      return c;
    }
    able[n++] = int(i);
  }
  const float rest = 1.6f - 0.4f * float(s.skill);
  if (n > 0 && s.rested_s >= rest * roll.next()) {
    c.what = LentDo::attack;
    c.attack = int16_t(able[std::min(n - 1, int(roll.next() * float(n)))]);
    return c;
  }
  if (s.hurt > 0.3f * s.full && !s.blocked && roll.next() < 0.3f) {
    c.what = LentDo::hide;
    c.for_s = 3;
  } else if (n > 0 && roll.next() < 0.4f) {
    c.what = LentDo::aside;
    c.side = roll.next() < 0.5f ? int16_t(-1) : int16_t(1);
  } else if (n == 0 && s.clear && !s.blocked) {  // too near for all it has: away from him
    bool near = false;
    for (const LentAttack& a : k.attacks) near = near || s.dist < a.nearest;
    if (near) c.what = LentDo::back;
  }
  return c;
}
inline bool lent_usual_notices(const LentMonster&, const LentGlance& g, const LentRoll&) {
  return g.clear && g.dist < 2000 && (g.turned <= 75 || g.dist < 120 || (g.fired && g.dist < 1000));
}
inline LentTaken lent_usual_struck(const LentMonster&, const LentBlow& b, LentMemory&,
                                   const LentRoll& roll) {
  LentTaken t;
  t.flinches = b.may_flinch && b.skill < 3 && roll.next() < 0.6f;
  return t;
}

inline LentChoice lent_decides(const LentMonster& k, const LentSense& s, LentMemory& m,
                               const LentRoll& roll) {
  return k.mind != nullptr ? k.mind(k, s, m, roll) : lent_usual_mind(k, s, m, roll);
}
inline bool lent_notices(const LentMonster& k, const LentGlance& g, const LentRoll& roll) {
  return k.notices != nullptr ? k.notices(k, g, roll) : lent_usual_notices(k, g, roll);
}

inline void lent_shows(LentLife& l, int run, float now) {
  if (int(l.run) == run && l.run_from > 0) return;
  l.run = float(run);
  l.run_from = now;
}
// The baked model's frame at `now`: round again, or held on the last.
inline int lent_frame_at(const LentMonster& k, const LentLife& l, float now) {
  const int run = int(l.run);
  const LentFrames f = lent_frames(k, run);
  if (f.count < 1) return 0;
  const int step = std::max(0, int(std::floor((now - l.run_from) / kLentThink + 0.5f)));
  return f.first + (k.runs[size_t(run)].once ? std::min(step, f.count - 1) : step % f.count);
}

// It has found a foe: its mind is asked on the next think.
inline void lent_wakes(LentLife& l, float now, float health) {
  l.awake_at = l.seen_at = l.rested_at = now;
  l.health_seen = health;
  l.doing = kLentNothing;
  l.until = now;
}

// A blow it lives through or dies of: what its own rules make of it. A flinch breaks off what it
// was doing and shows a pain's run; `says` is the cry, empty for none.
inline LentTaken lent_struck(const LentMonster& k, LentLife& l, LentBlow b, float now,
                             const LentRoll& roll) {
  b.may_flinch = now >= l.may_flinch_at && l.doing != kLentFlinch;
  b.doing_attack = l.doing == float(LentDo::attack) ? int16_t(l.attack) : int16_t(-1);
  LentTaken t = k.struck != nullptr ? k.struck(k, b, l.memory, roll)
                                    : lent_usual_struck(k, b, l.memory, roll);
  if (k.first_pain < 0 || k.pains < 1) t.flinches = false;
  if (b.points * t.share >= b.health) {
    t.flinches = false;
    t.says = {};
    return t;
  }
  if (!t.flinches) {
    // Hurt while it does nothing that can't wait: it thinks again.
    if (l.doing != kLentFlinch && l.doing != float(LentDo::attack)) l.until = now;
    return t;
  }
  const int run = k.first_pain + std::min(k.pains - 1, int(roll.next() * float(k.pains)));
  l.may_flinch_at = now + k.pain_wait_s;
  l.doing = kLentFlinch;
  l.run_from = 0;
  lent_shows(l, run, now);
  l.until = now + float(lent_frames(k, run).count) * kLentThink;
  if (t.says.empty()) t.says = lent_one_of(k.pain, roll);
  return t;
}

// Whether, killed by a blow that leaves it `health`, it will get up again; counted when it will.
inline bool lent_will_rise(const LentMonster& k, LentLife& l, float health) {
  if (health <= k.gib_health || float(k.rises) <= l.rises) return false;
  l.rises += 1;
  return true;
}

template <class Body>
void lent_begins_attack(const LentMonster& k, LentLife& l, Body& b, const LentChoice& c) {
  const LentAttack& a = k.attacks[size_t(c.attack)];
  const float now = b.now();
  l.doing = float(LentDo::attack);
  l.attack = float(c.attack);
  l.strikes = c.shots > 0 ? float(c.shots) : float(a.shots);
  l.struck = 0;
  l.next_strike = now + a.windup_s;
  l.until = l.next_strike + (l.strikes - 1) * a.every_s + a.recover_s;
  l.spread = c.spread < 0 ? a.spread : c.spread;
  l.harm = c.harm;
  l.run_from = 0;
  lent_shows(l, a.run, now);
  if (!a.start_sound.empty()) b.say(a.start_sound);
}

// One step of the attack it is in; false once it is over.
template <class Body>
bool lent_attacks(const LentMonster& k, LentLife& l, Body& b, const LentSense& s) {
  const LentAttack& a = k.attacks[size_t(l.attack)];
  const float now = b.now();
  b.face(k.turn * kLentThink);
  if (a.moves > 0 && s.dist > 48) b.go(a.moves * kLentThink);
  while (l.strikes > 0 && now + 0.001f >= l.next_strike) {
    b.strike(a, int(l.struck), l.spread, l.harm);
    l.struck += 1;
    l.strikes -= 1;
    l.next_strike += a.every_s;
  }
  if (l.strikes > 0 || now + 0.001f < l.until) return true;
  l.last_attack = l.attack;
  l.rested_at = now;
  l.doing = kLentNothing;
  return false;
}

// THE THINK. False when it has no foe left: the game sends it back to its post.
template <class Body>
bool lent_think(const LentMonster& k, LentLife& l, Body& b) {
  const float now = b.now();
  LentSense s;
  if (!b.sense(s)) {
    l.doing = kLentNothing;
    return false;
  }
  if (s.sees) l.seen_at = now;
  if (l.doing == kLentFlinch) {
    if (now + 0.001f < l.until) {
      b.show(lent_frame_at(k, l, now));
      return true;
    }
    l.doing = kLentNothing;
  }
  if (l.doing == float(LentDo::attack) && lent_attacks(k, l, b, s)) {
    b.show(lent_frame_at(k, l, now));
    return true;
  }
  if (l.doing == kLentNothing || l.ended > 0 || now + 0.001f >= l.until) {
    s.time = now;
    s.awake_s = now - l.awake_at;
    s.hurt = std::max(0.0f, l.health_seen - s.health);
    s.unseen_s = now - l.seen_at;
    s.rested_s = now - l.rested_at;
    s.last_attack = int16_t(l.last_attack);
    s.arrived = l.ended == 1;
    s.blocked = l.ended == 2;
    LentChoice c = lent_decides(k, s, l.memory, b.roll());
    if (c.what == LentDo::attack && !lent_can(k, s, c.attack)) c.what = LentDo::hunt;
    l.health_seen = s.health;
    l.ended = 0;
    if (!c.says.empty()) b.say(c.says);
    if (c.what == LentDo::attack) {
      lent_begins_attack(k, l, b, c);
      lent_attacks(k, l, b, s);
      b.show(lent_frame_at(k, l, now));
      return true;
    }
    l.doing = float(c.what);
    l.until = now + std::max(c.for_s, kLentThink);
    l.speed = c.speed > 0 ? c.speed : k.run_speed;
    l.side = c.side < 0 ? -1.0f : 1.0f;
  }
  const float step = l.speed * kLentThink;
  int run = l.speed <= (k.walk_speed + k.run_speed) / 2 ? k.walk : k.run;
  switch (LentDo(int(l.doing))) {
    case LentDo::hold:
    case LentDo::attack:
      b.face(k.turn * kLentThink);
      run = k.stand;
      break;
    case LentDo::hunt:
      if (!b.go(step)) l.ended = 2;
      break;
    case LentDo::hide:
      switch (b.hide(step)) {
        case LentCover::going:
          break;
        case LentCover::there:
          run = k.stand;
          l.ended = 1;
          break;
        case LentCover::none:
          l.ended = 2;
          break;
      }
      break;
    case LentDo::aside:
      b.face(k.turn * kLentThink);
      if (!b.aside(step, int(l.side))) l.ended = 2;
      break;
    case LentDo::back:
      b.face(k.turn * kLentThink);
      if (!b.back(step)) l.ended = 2;
      break;
  }
  lent_shows(l, run, now);
  b.show(lent_frame_at(k, l, now));
  return true;
}

}  // namespace ge::classic
