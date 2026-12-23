// WHOM THROWN FIRE REACHES (shooter/flame_stream.hpp is the fire): the half that knows bodies, for
// the side that judges. A flame has hold of a body when the body's place is inside the flame's
// width and a line between them is clear; its holder is spared but for a small share of that. A
// body is touched once in a while (`every`), however many flames are on him, so what fire does
// goes by the time spent in it and never by how dense a jet a game throws or how fast it steps.
//
//   if (touch_due(b.next_touch, now))      a body that can be touched again
//     if (const FlameJet* by = flames_on(stream, rule, b.number, b.place, clear))
//       touched(b, by->holder);  b.next_touch = touched_until(b.next_touch, now, rule.every)
//
// And what a touch may do beside harm: a body HEATS (`warm_body`): each touch warms him, he cools
// by himself, and past the rule's mark he catches fire. A game with no such thing leaves it.
//
// ge:summary Whom thrown fire reaches, how often, and a body's heat until he catches fire
// ge:keywords flamethrower flame-reach burn heat ignite alight catch-fire cooling touch blame
// ge:keywords flames_on flame_holds touch_due touched_until warm_body body-heat
// ge:skill shooter
// ge:test tests/shooter_flame_stream_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>

#include "shooter/flame_stream.hpp"
#include "shooter/vec.hpp"

namespace ge::shooter {

struct FlameTouch {
  float every = 0.1f;  // s between two touches of one body
  float least = 24;    // u: a flame narrower than this still reaches so far
  float own = 0.1f;    // the share of its reach that takes hold of its own holder
};

// Whether a flame `width` wide at `flame` has hold of a body whose place is `body`.
inline bool flame_holds(const FlameTouch& rule, float width, Vec3f flame, Vec3f body, bool own) {
  const float reach = std::max(width, rule.least) * (own ? rule.own : 1.0f);
  const Vec3f d = body - flame;
  return dot(d, d) < reach * reach;
}

// The jet whose flame has hold of the body `number` at `body`: the first opened, or null.
// `clear(flame, body, number)` says whether nothing stands between the two.
template <class Clear>
const FlameJet* flames_on(const FlameStream& s, const FlameTouch& rule, int32_t number, Vec3f body,
                          Clear&& clear) {
  for (const FlameJet& j : s.jets)
    for (const Flame& f : j.flames)
      if (flame_holds(rule, flame_width(j.law, f), f.at, body, j.holder == number) &&
          clear(f.at, body, number))
        return &j;
  return nullptr;
}

inline bool touch_due(double next, double now) { return now >= next; }

// When a body touched `now` can be touched again. A touch that came late by less than `every` gives
// the wait back, so a rule keeps its pace whatever the step.
inline double touched_until(double next, double now, float every) {
  const double wait = static_cast<double>(every);
  return (now - next < wait ? next : now) + wait;
}

struct HeatRule {
  float warms = 5;     // heat a touch adds
  float cools = 2.5f;  // heat lost each second
  float lights = 50;   // a body hotter than this catches fire
};

struct BodyHeat {
  float heat = 0;
  double at = 0;  // s: the moment `heat` is true for
};

inline float heat_left(const HeatRule& rule, const BodyHeat& b, double now) {
  return std::max(b.heat - rule.cools * static_cast<float>(std::max(now - b.at, 0.0)), 0.0f);
}

// One touch at `now`: true when he is hot enough to burn by himself.
inline bool warm_body(const HeatRule& rule, BodyHeat& b, double now) {
  b.heat = heat_left(rule, b, now) + rule.warms;
  b.at = now;
  return b.heat > rule.lights;
}

}  // namespace ge::shooter
