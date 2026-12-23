// THROWN FIRE: a jet of flames any shooter's flamethrower, fire trap or burning breath can throw,
// the same for the server that judges it and the client that draws it.
//
// A FLAME is one lick of the fire: a place, a way, a speed and the moment it was lit. It has no
// weight and nothing random in it, so two sides told the same nozzle throw the same fire. A JET is
// everything one holder's nozzle has lit since it was opened; a STREAM is every jet alive.
//
// - LIT: a held nozzle lights a flame each time the last has gone `gap` units, from where the
//   nozzle was at that moment (it is told once a step; between two tellings it goes in a straight
//   line). So a jet is as dense at 20 steps a second as at 200. A nozzle that is not told for one
//   step has been let go: held again, it opens a new jet, and nothing fills the pause.
// - SLOWS: the launch speed falls steadily to a crawl, worked out exactly over any step. A law may
//   have the fire behind push the flames ahead (`push`), as long as the holder looks the way he did
//   when they were lit.
// - SWELLS: a narrow throat first, then out to its widest; by its age alone.
// - PILES UP: a flame is swept as a small box on every step, by the game's own sweep. At a wall it
//   stops, turns (`turn`: 1 lies along the wall, 2 bounces off it), loses most of its speed, and
//   goes on swelling: a crowd of slow, wide flames is what fire against a wall is.
// - GOES OUT: when its life is over, inside something solid, or in the sky.
//
// The numbers are a game's (`FlameLaw`), handed in with the nozzle: a game with a table of its own
// fills them all, one with only a reach and a life takes `flame_law`. A pilot flame is a nozzle
// with a law of its own (short, slow, with a `rise`). Whom the fire reaches and what it does to
// him is the other half: shooter/flame_reach.hpp.
//
//   feed_flames(s, nozzle, now)          each held nozzle, once a step
//   step_flames(s, now, sweep)           then the fire up to `now`
//   for (const FlameJet& j : s.jets) for (const Flame& f : j.flames) ... flame_width(j.law, f)
//
// A game that keeps its flames elsewhere (a program's entities) flies one with `light_flame` and
// `fly_flame`. Header only, so a rules package needs nothing linked.
//
// ge:summary Thrown fire: a flamethrower's jet that slows, swells and piles up at walls
// ge:keywords flamethrower flame-stream flame fire jet nozzle fire-trap breath thrown-fire pilot
// ge:keywords flame_law feed_flames step_flames fly_flame light_flame flame_width frame-rate
// ge:skill shooter
// ge:test tests/shooter_flame_stream_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::shooter {

// A game's numbers for one kind of fire. Units are the map's, times seconds.
struct FlameLaw {
  float launch = 900;     // u/s: how fast a full-force flame leaves
  float launch_weak = 1;  // the share of it the weakest nozzle still has
  float drag = 900;       // u/s lost each second
  float drag_after = 0;   // s after it is lit the drag begins
  float crawl = 60;       // u/s: never slower
  float push = 0;         // the share of the drag the fire behind it makes good (0: none)
  float push_cone = 0;    // 1 - the cosine off the look it left with at which the push is gone

  float life = 1;     // s a full-force flame burns; a weak one up to twice as long
  float gap = 16;     // u between two flames as they leave at the launch speed
  int32_t most = 32;  // flames a nozzle lights in a step at most, spread over it

  float widest = 100;     // u: a full-force flame's size at its widest
  float widest_weak = 1;  // the share of it the weakest nozzle still has
  float throat = 150;     // u of a full-force jet that are still narrow
  float swell = 0.5f;     // the share of a life it takes to swell from the throat to the widest

  float box = 4;               // u each way: what is swept, whatever the size
  float turn = 1.3f;           // the share of its way into a wall it loses: 1 along it, 2 off it
  float keep_square = 0.125f;  // the speed left after meeting a wall square on
  float keep_along = 0.3125f;  // and after grazing one
  float wall_most = 1e9f;      // u/s: never faster than this off a wall (but never under the crawl)

  float rise = 0;  // u/s^2 it is lifted by (a pilot flame)
};

inline bool operator==(const FlameLaw& a, const FlameLaw& b) {
  return a.launch == b.launch && a.launch_weak == b.launch_weak && a.drag == b.drag &&
         a.drag_after == b.drag_after && a.crawl == b.crawl && a.push == b.push &&
         a.push_cone == b.push_cone && a.life == b.life && a.gap == b.gap && a.most == b.most &&
         a.widest == b.widest && a.widest_weak == b.widest_weak && a.throat == b.throat &&
         a.swell == b.swell && a.box == b.box && a.turn == b.turn &&
         a.keep_square == b.keep_square && a.keep_along == b.keep_along &&
         a.wall_most == b.wall_most && a.rise == b.rise;
}

// The law of a fire that burns `life` seconds, gets `reach` units in the open and ends
// `widest` units wide: it has lost nine tenths of its launch speed when it goes out.
inline FlameLaw flame_law(float reach, float life, float widest) {
  FlameLaw law;
  constexpr float kLost = 0.9f;
  law.life = life;
  law.launch = reach / (life * (1 - kLost / 2));
  law.drag = kLost * law.launch / life;
  law.crawl = (1 - kLost) * law.launch;
  law.widest = widest;
  law.throat = reach / 4;
  return law;
}

struct Flame {
  Vec3f at;
  Vec3f way;       // where it goes, length one
  Vec3f look;      // where its holder looked as it left (turned with it at a wall)
  double lit = 0;  // s: when it was lit
  double now = 0;  // s: the moment `at` is true for
  float speed = 0;
  float force = 1;   // its nozzle's, 0..1
  bool out = false;  // gone out before its time
};

// What a game's sweep of a box from one place to another answers.
struct FlameHit {
  float share = 1;     // of the way done, 0..1 (1: nothing met)
  Vec3f normal;        // the way the surface it met faces
  bool solid = false;  // it began inside something: the flame goes out
  bool sky = false;    // what it met is sky: the flame goes out
};

// The answer for a game whose maps are traced by lines alone: a line from `from` to `to` met a
// surface facing `normal` at `met` of its way (1: nothing), and the flame stops `box` units off it.
inline FlameHit flame_stop(Vec3f from, Vec3f to, float met, Vec3f normal, float box) {
  if (met >= 1) return {};
  Vec3f way = to - from;
  const float length = normalize(way);
  if (length == 0) return {};
  const float off = box / std::max(-dot(way, normal), 0.25f);  // along the way
  return {.share = std::clamp(met - off / length, 0.0f, 1.0f), .normal = normal};
}

inline float flame_age(const Flame& f) { return static_cast<float>(f.now - f.lit); }

inline float weakened(float least, float force) { return least + (1 - least) * force; }

inline float flame_life(const FlameLaw& law, float force) {
  return law.life / weakened(0.5f, force);
}

inline bool flame_over(const FlameLaw& law, const Flame& f) {
  return f.out || flame_age(f) > flame_life(law, f.force);
}

// How wide the flame is, by its age alone.
inline float flame_width(const FlameLaw& law, const Flame& f) {
  const float age = flame_age(f);
  const float narrow = law.throat / law.launch;  // s in the throat
  const float widest = law.widest * weakened(law.widest_weak, f.force);
  const float grown = f.force + law.widest / law.life * std::min(age, narrow);
  const float swelled = law.widest / (law.life * law.swell) * std::max(age - narrow, 0.0f);
  return std::min(grown + swelled, std::max(widest, f.force));
}

// A flame leaving `at` along `way` at the moment `t`, its holder looking along `look`.
inline Flame light_flame(const FlameLaw& law, Vec3f at, Vec3f way, Vec3f look, float force,
                         double t) {
  Flame f;
  f.at = at;
  f.way = way;
  f.look = look;
  f.lit = f.now = t;
  f.force = force;
  f.speed = std::max(law.launch * weakened(law.launch_weak, force), law.crawl);
  return f;
}

// How far `f` gets in the next `dt` seconds, its speed brought up to their end. `help` is the
// share of the drag made good behind it.
inline float flame_run(const FlameLaw& law, Flame& f, float dt, float help) {
  const float free = std::clamp(law.drag_after - flame_age(f), 0.0f, dt);
  const float loss = law.drag * (1 - help);
  const float left = dt - free;
  const float slowing =
      loss * left > f.speed - law.crawl ? (f.speed - law.crawl) / loss : left;  // s until it crawls
  const float end = slowing < left ? law.crawl : f.speed - loss * left;
  const float run =
      f.speed * free + (f.speed + end) * 0.5f * slowing + law.crawl * (left - slowing);
  f.speed = end;
  return run;
}

// The flame turned by a wall facing `normal`.
inline void turn_flame(const FlameLaw& law, Flame& f, Vec3f normal) {
  const float into = std::clamp(-dot(f.way, normal), 0.0f, 1.0f);  // 1 square on, 0 along it
  Vec3f way = mad(f.way, into * law.turn, normal);
  if (normalize(way) > 0) f.way = f.look = way;
  const float kept = law.keep_along + (law.keep_square - law.keep_along) * into;
  f.speed = std::max(std::min(f.speed * kept, law.wall_most), law.crawl);
}

// `f` flown up to the moment `t`: `sweep(from, to, box)` answers a FlameHit for a box reaching
// `box` units each way. `help` as in flame_run.
template <class Sweep>
void fly_flame(const FlameLaw& law, Flame& f, double t, float help, Sweep&& sweep) {
  constexpr int kTurns = 4;  // walls met in one step at most: in a corner the rest is lost
  float dt = static_cast<float>(t - f.now);
  for (int turn = 0; turn < kTurns && dt > 0 && !f.out; ++turn) {
    const float age = flame_age(f);
    const float run = flame_run(law, f, dt, turn == 0 ? help : 0);
    Vec3f to = mad(f.at, run, f.way);
    to.z += law.rise * dt * (age + dt / 2);
    const FlameHit hit = sweep(f.at, to, law.box);
    f.at = mad(f.at, hit.solid ? 0.0f : hit.share, to - f.at);
    f.out = hit.solid || (hit.share < 1 && hit.sky);
    if (hit.share >= 1 || f.out) break;
    turn_flame(law, f, hit.normal);
    f.now += static_cast<double>(dt * hit.share);
    dt *= 1 - hit.share;
  }
  f.now = t;
}

// A nozzle burning this step.
struct FlameNozzle {
  int32_t holder = 0;  // whose it is: one nozzle each
  FlameLaw law;
  Vec3f at;
  Vec3f way;   // where it points, length one
  Vec3f look;  // where its holder looks, length one (usually `way`)
  float force = 1;
};

struct FlameJet {
  int32_t holder = 0;
  FlameLaw law;
  std::vector<Flame> flames;  // the first lit first
  FlameNozzle told;           // as last fed
  double told_at = 0;
  double due = 0;     // when the next flame is lit
  bool held = false;  // fed since the last step
  bool open = false;  // the next feeding goes on with this jet
};

struct FlameStream {
  std::vector<FlameJet> jets;  // the first opened first
  double now = 0;              // the last step's moment
};

inline void clear_flames(FlameStream& s) { s.jets.clear(); }

// The jet `n` goes on with; a new one after a pause, or when its fire is another's now.
inline FlameJet& jet_of(FlameStream& s, const FlameNozzle& n, double t) {
  const auto it = std::find_if(s.jets.begin(), s.jets.end(), [&n](const FlameJet& j) {
    return j.open && j.holder == n.holder && j.law == n.law;
  });
  if (it != s.jets.end()) return *it;
  for (FlameJet& old : s.jets) old.open = old.open && old.holder != n.holder;  // burns out alone
  return s.jets.emplace_back(
      FlameJet{.holder = n.holder, .law = n.law, .flames = {}, .told = n, .told_at = t, .due = t});
}

// The nozzle on its way from `a` to `b`, `share` of it done.
inline FlameNozzle nozzle_between(const FlameNozzle& a, const FlameNozzle& b, float share) {
  FlameNozzle n = b;
  n.at = mad(a.at, share, b.at - a.at);
  n.way = mad(a.way, share, b.way - a.way);
  if (normalize(n.way) == 0) n.way = b.way;
  return n;
}

// The nozzle `n` burning at the moment `t`; before `step_flames` to that moment.
inline void feed_flames(FlameStream& s, const FlameNozzle& n, double t) {
  FlameJet& jet = jet_of(s, n, t);
  jet.held = jet.open = true;
  const FlameNozzle before = std::exchange(jet.told, n);
  const double since = std::exchange(jet.told_at, t);
  if (n.force <= 0) {
    jet.due = t;
    return;
  }
  // A step too long for the jet's density spreads `most` flames over itself.
  const double every = std::max(static_cast<double>(n.law.gap / (n.law.launch * n.force)),
                                (t - jet.due) / (n.law.most - 0.5));
  for (; jet.due <= t; jet.due += every) {
    const double done = t > since ? (jet.due - since) / (t - since) : 1;
    const FlameNozzle then =
        nozzle_between(before, n, std::clamp(static_cast<float>(done), 0.0f, 1.0f));
    jet.flames.push_back(light_flame(n.law, then.at, then.way, n.look, n.force, jet.due));
  }
}

// Every flame flown up to the moment `t`, the ones that are over gone. `sweep(holder, from, to,
// box)` is the game's own: what stops fire, the holder himself never.
template <class Sweep>
void step_flames(FlameStream& s, double t, Sweep&& sweep) {
  if (t < s.now) clear_flames(s);  // the clock went back: another map, or a recording sought
  s.now = t;
  for (FlameJet& j : s.jets) {
    for (Flame& f : j.flames) {
      float help = 0;
      if (j.held && j.law.push > 0 && j.law.push_cone > 0) {
        // Nearly the whole push within a small wobble of the aim, then it is quickly gone.
        const float off = (1 - dot(j.told.look, f.look)) / j.law.push_cone;
        const float on = std::clamp(1 - off, 0.0f, 1.0f);
        help = j.law.push * on * on * on * on;
      }
      fly_flame(j.law, f, t, help,
                [&](Vec3f from, Vec3f to, float box) { return sweep(j.holder, from, to, box); });
    }
    std::erase_if(j.flames, [&](const Flame& f) { return flame_over(j.law, f); });
    j.open = j.held;
    j.held = false;
  }
  std::erase_if(s.jets, [](const FlameJet& j) { return !j.open && j.flames.empty(); });
}

}  // namespace ge::shooter
