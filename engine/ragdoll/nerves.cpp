// The manners of dying, joint by joint. Each is a table of what a muscle group wants (angles, in
// degrees, in the skeleton's own signs: a knee and a spine bend by less than 0, an elbow and a hip
// by more), how strong it still is, how long it holds and how long it takes to let go; the chance
// in every number comes from the corpse's seed.
//
// What the numbers rest on: people filmed while they faint go down slack with the knees folding
// about as often as stiff with the legs straight, and jerk in small uneven bursts here and there
// from two or three seconds on, for some six seconds; people knocked out by a blow to the head
// often hold their arms up, one bent and one straight, for a few seconds before they go slack.
//
// ge:summary Each manner of dying as muscle aims and let-go times, the twitches and the breath
// ge:keywords ragdoll nerves begin_dying run_nerves manner table tone twitch burst jerk breath step
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#include "ragdoll/nerves.hpp"

#include <algorithm>
#include <cmath>

#include "ragdoll/corpse.hpp"
#include "ragdoll/turn.hpp"

namespace ge::ragdoll {

namespace {

using core::chance;
using core::range;
using detail::dot;
using detail::length;
using detail::sub;

constexpr double kRad = 3.14159265358979323846 / 180;

bool leg(PartKind k) { return k == PartKind::thigh || k == PartKind::shin || k == PartKind::foot; }
bool spine(PartKind k) { return k == PartKind::belly || k == PartKind::chest; }
bool head(PartKind k) { return k == PartKind::head || k == PartKind::neck || k == PartKind::jaw; }

struct Aim {
  double tone, hold_s, fade_s;
  double flex, side;  // degrees; 999 keeps the angle it died with
  double reach_s;
};
constexpr double kKeep = 999;

// The facts of a death the tables read.
struct Death {
  Manner manner;
  bool from_behind = false;  // pushed the way it faces
  double hard = 0;           // the push, heights/s
  int32_t weak = 0;          // the side that gives way first
  int32_t bent = 1;          // a stiff body's bent arm
};

Aim aim_of(Corpse& c, const Death& d, const Solid& s) {
  core::Rng& r = c.rng;
  const PartKind k = s.kind;
  const bool first = s.side == d.weak;  // this limb goes before the other
  const double late = first ? 0 : range(r, 0.04, 0.14);
  switch (d.manner) {
    case Manner::drop:
      if (k == PartKind::shin) return {0.35, 0.05 + late, 0.12, -60, kKeep, 0.12};
      if (k == PartKind::thigh) return {0.25, 0.05 + late, 0.12, 40, kKeep, 0.12};
      if (spine(k)) return {0.3, range(r, 0.02, 0.10), 0.18, kKeep, kKeep, 0.1};
      if (head(k)) return {0.2, 0, 0.06, kKeep, kKeep, 0.1};
      return {0.15, 0, range(r, 0.05, 0.15), kKeep, kKeep, 0.1};
    case Manner::topple: {
      const double hold = range(r, 0.9, 1.5), fade = range(r, 0.4, 0.9);
      if (k == PartKind::shin) return {1, hold, fade, -3, 0, 0.12};
      if (k == PartKind::thigh) return {1, hold, fade, d.from_behind ? 6.0 : -4.0, 4, 0.12};
      if (k == PartKind::foot) return {1, hold, fade, -14, 0, 0.15};
      if (spine(k)) return {1, hold, fade, 5, 0, 0.15};
      if (head(k)) return {0.8, hold, fade, 8, 0, 0.2};
      const bool bent = s.side == d.bent;
      if (k == PartKind::upper_arm)
        return {0.9, hold + 0.4, fade, bent ? 48.0 : 72.0, bent ? 26.0 : 12.0, 0.22};
      if (k == PartKind::forearm) return {0.9, hold + 0.5, fade, bent ? 104.0 : 12.0, 0, 0.22};
      return {0.8, hold + 0.6, fade, bent ? 34.0 : -20.0, 0, 0.25};
    }
    case Manner::fold:
      if (k == PartKind::shin)
        return {0.7, 0.10 + late, range(r, 0.15, 0.35), -75, kKeep, range(r, 0.25, 0.4)};
      if (k == PartKind::thigh)
        return {0.6, 0.12 + late, range(r, 0.2, 0.4), d.from_behind ? 10.0 : 62.0, kKeep, 0.3};
      if (spine(k))
        return {0.8,
                range(r, 0.3, 0.6),
                0.4,
                d.from_behind ? 13.0 : range(r, -34, -22),
                range(r, -8, 8),
                0.14};
      if (head(k)) return {0.7, range(r, 0.2, 0.5), 0.3, d.from_behind ? 24.0 : -22.0, 0, 0.12};
      if (k == PartKind::upper_arm)
        return {0.7,
                range(r, 0.35, 0.8),
                0.3,
                d.from_behind ? -30.0 : range(r, 18, 40),
                d.from_behind ? 40.0 : -8.0,
                0.2};
      if (k == PartKind::forearm)
        return {0.7, range(r, 0.35, 0.8), 0.3, d.from_behind ? 35.0 : range(r, 85, 115), 0, 0.2};
      return {0.3, 0.2, 0.3, kKeep, kKeep, 0.2};
    case Manner::buckle:
      if (leg(k) && first) return {0.05, 0, 0.05, kKeep, kKeep, 0.1};
      if (leg(k)) return {0.85, range(r, 0.18, 0.35), 0.35, kKeep, kKeep, 0.2};
      if (spine(k)) return {0.7, range(r, 0.3, 0.6), 0.4, -12, first ? 10.0 : -10.0, 0.2};
      if (head(k)) return {0.6, range(r, 0.4, 0.8), 0.3, kKeep, 0, 0.2};
      if (k == PartKind::upper_arm) return {0.6, range(r, 0.4, 0.8), 0.3, 40, 48, 0.2};
      if (k == PartKind::forearm) return {0.6, range(r, 0.4, 0.8), 0.3, 38, 0, 0.2};
      return {0.4, 0.4, 0.3, -30, kKeep, 0.2};
    case Manner::reel:
      if (leg(k))
        return {0.9, range(r, 0.42, 0.62) + late, range(r, 0.15, 0.3), kKeep, kKeep, 0.12};
      if (spine(k)) return {0.7, range(r, 0.3, 0.6), 0.4, d.from_behind ? 10.0 : -20.0, 0, 0.15};
      if (head(k)) return {0.5, range(r, 0.2, 0.5), 0.3, d.from_behind ? 20.0 : -20.0, 0, 0.15};
      if (k == PartKind::upper_arm)
        return {0.55, range(r, 0.3, 0.7), 0.3, range(r, 20, 70), range(r, 25, 60), 0.2};
      if (k == PartKind::forearm) return {0.5, range(r, 0.3, 0.7), 0.3, range(r, 25, 70), 0, 0.2};
      return {0.3, 0.3, 0.3, kKeep, kKeep, 0.2};
    case Manner::thrown: {
      const double t = 0.22 / (1 + 0.15 * d.hard);
      const double hold = range(r, 0.05, 0.35);
      if (k == PartKind::shin) return {t, hold, 0.3, range(r, -80, -25), kKeep, 0.2};
      if (k == PartKind::thigh) return {t, hold, 0.3, range(r, 5, 60), range(r, 0, 25), 0.2};
      if (spine(k)) return {0.4, hold, 0.3, range(r, -20, 5), 0, 0.2};
      if (k == PartKind::upper_arm) return {t, hold, 0.3, range(r, 10, 100), range(r, 20, 80), 0.2};
      if (k == PartKind::forearm) return {t, hold, 0.3, range(r, 20, 80), 0, 0.2};
      return {t, hold, 0.2, kKeep, kKeep, 0.2};
    }
    case Manner::sag:
      if (k == PartKind::shin) return {0.6, 0.1 + late, range(r, 0.5, 0.9), -70, kKeep, 0.7};
      if (k == PartKind::thigh) return {0.5, 0.15 + late, range(r, 0.5, 0.9), 45, kKeep, 0.7};
      if (spine(k)) return {0.6, range(r, 0.3, 0.7), 0.7, -16, kKeep, 0.6};
      if (head(k)) return {0.4, 0.05, 0.5, -20, kKeep, 0.4};
      return {0.35, range(r, 0.1, 0.4), 0.5, kKeep, kKeep, 0.3};
    case Manner::none:
      break;
  }
  return {0, 0, 0.1, kKeep, kKeep, 0.1};
}

// A beast on four legs, or three, or none: its angles count from the pose it was marked in, and
// it keels over to one side, the legs on the other the last to push.
Aim beast_aim(Corpse& c, const Death& d, const Solid& s) {
  core::Rng& r = c.rng;
  const PartKind k = s.kind;
  const bool upper = k == PartKind::thigh || k == PartKind::upper_arm;
  const bool limb = upper || leg(k) || k == PartKind::forearm || k == PartKind::hand ||
                    k == PartKind::limb || k == PartKind::wing;
  const double hold = range(r, 0.22, 0.42), fade = range(r, 0.2, 0.4);
  if (d.manner == Manner::thrown) {
    if (limb) return {0.2, hold, 0.3, range(r, -35, 35), upper ? range(r, 0, 25) : kKeep, 0.2};
    return {0.35, hold, 0.3, kKeep, kKeep, 0.2};
  }
  if (d.manner == Manner::drop) {
    if (limb) return {0.25, s.side == d.weak ? 0.0 : range(r, 0.05, 0.14), 0.12, kKeep, kKeep, 0.1};
    return {0.2, range(r, 0.02, 0.1), 0.15, kKeep, kKeep, 0.1};
  }
  const bool stiff = d.manner == Manner::topple;
  if (limb && s.side == d.weak && !stiff) return {0.15, 0, 0.1, kKeep, kKeep, 0.1};
  if (limb) {
    const double on = stiff ? range(r, 0.8, 1.4) : hold;
    const double out = s.side == d.weak ? -12 : 30;
    return {1, on, fade, stiff ? (upper ? 0.0 : 8.0) : kKeep, upper ? out : kKeep, 0.16};
  }
  if (spine(k)) return {0.6, hold, 0.4, stiff ? 8 : range(r, -14, 4), 12.0 * d.weak, 0.2};
  if (head(k))
    return {0.45, range(r, 0.1, 0.4), 0.3, stiff ? 20 : range(r, -20, 5), 10.0 * d.weak, 0.2};
  return {0.4, range(r, 0.3, 0.7), 0.5, range(r, -20, 20), range(r, -20, 20), 0.3};
}

Manner pick_manner(Corpse& c, const Blow& blow, int32_t part, double hard) {
  core::Rng& r = c.rng;
  const PartKind k = c.body->part[static_cast<size_t>(part)].kind;
  if (blow.kind == Blow::blast || hard > 4.5) return Manner::thrown;
  if (blow.kind == Blow::fall) return chance(r, 0.6) ? Manner::sag : Manner::drop;
  if (blow.kind == Blow::beam) return chance(r, 0.7) ? Manner::topple : Manner::drop;
  if (head(k)) return chance(r, 0.36) ? Manner::topple : Manner::drop;
  if (leg(k)) return Manner::buckle;
  if (hard > 1.6) return chance(r, 0.7) ? Manner::reel : Manner::fold;
  const double u = core::next(r);
  if (k == PartKind::belly || k == PartKind::pelvis)
    return u < 0.7 ? Manner::fold : u < 0.85 ? Manner::sag : Manner::drop;
  return u < 0.38 ? Manner::fold : u < 0.68 ? Manner::reel : u < 0.86 ? Manner::drop : Manner::sag;
}

// How often each part is the one that jerks.
double jerks(PartKind k) {
  switch (k) {
    case PartKind::hand:
      return 3;
    case PartKind::forearm:
      return 3.5;
    case PartKind::foot:
      return 2.6;
    case PartKind::shin:
      return 2.4;
    case PartKind::upper_arm:
      return 1.8;
    case PartKind::thigh:
      return 1.2;
    case PartKind::head:
      return 0.8;
    case PartKind::tail:
    case PartKind::wing:
    case PartKind::limb:
      return 2.5;
    case PartKind::belly:
    case PartKind::chest:
      return 0.5;
    default:
      return 0.4;
  }
}

int32_t pick_jerk(Corpse& c) {
  double sum = 0;
  const auto weight = [&](size_t i) {
    const Solid& s = c.body->part[i];
    return s.parent < 0 || c.joint[i].torn || c.joint[i].hanging || s.muscle <= 0 ? 0
                                                                                  : jerks(s.kind);
  };
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) sum += weight(i);
  double at = core::next(c.rng) * sum;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    at -= weight(i);
    if (at < 0) return static_cast<int32_t>(i);
  }
  return -1;
}

void jerk(Corpse& c, int32_t part, double force, double for_s) {
  if (part < 0) return;
  const auto i = static_cast<size_t>(part);
  Muscle& m = c.nerves.muscle[i];
  // Mostly the bending muscles, which are the stronger; now and then the other way.
  const PartKind k = c.body->part[i].kind;
  const double bends = k == PartKind::shin || spine(k) || head(k) ? -1 : 1;
  m.jerk = force * bends * (chance(c.rng, 0.75) ? 1 : -0.7);
  m.jerk_side = force * range(c.rng, -0.4, 0.4);
  m.jerk_until = c.time + for_s;
  const auto root = static_cast<size_t>(c.island[i]);
  c.asleep[root] = false;
  c.still_s[root] = 0;
}

// The legs of a body driven back or forward: the one that carries less swings after it, then the
// other, each a little too late.
void catch_step(Corpse& c, double t) {
  Nerves& nv = c.nerves;
  constexpr double kStep = 0.2;
  const auto stride = static_cast<int32_t>(t / kStep);
  if (stride > 2) return;
  // The way the body goes, against the way it faces (its pelvis's front is -z).
  const Vec3 front = turn_vec(c.part[0].at.q, {0, 0, -1});
  const double going = dot(c.part[0].v, front) / c.height;
  const int32_t swings = (stride & 1) == 0 ? nv.burst_part : -nv.burst_part;
  const double phase = t / kStep - stride;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    const Solid& s = c.body->part[i];
    if (!leg(s.kind) || s.side == 0) continue;
    Muscle& m = nv.muscle[i];
    const bool swing = s.side == swings;
    if (s.kind == PartKind::thigh)
      m.want[0] = kRad * (swing ? std::clamp(28 * going, -18.0, 55.0) + (going > 0 ? 12 : 0)
                                : std::clamp(-14 * going, -18.0, 25.0));
    if (s.kind == PartKind::shin) m.want[0] = kRad * (swing && phase < 0.6 ? -52 : -10);
    m.now = m.want;
  }
}

}  // namespace

const char* manner_name(Manner m) {
  constexpr const char* kNames[]{"none",   "drop", "topple", "fold",
                                 "buckle", "reel", "thrown", "sag"};
  return kNames[static_cast<size_t>(m)];
}

void begin_dying(Corpse& c, const Blow& blow, int32_t part, Manner manner) {
  Nerves& nv = c.nerves;
  core::Rng& r = c.rng;
  Death d;
  d.hard = length(blow.push) / c.height;
  d.manner = manner != Manner::none ? manner : pick_manner(c, blow, part, d.hard);
  const Vec3 front = turn_vec(c.part[0].at.q, {0, 0, -1});
  d.from_behind = dot(blow.push, front) > 0.2 * length(blow.push);
  const int32_t side = c.body->part[static_cast<size_t>(std::max(part, 0))].side;
  d.weak = side != 0 ? side : chance(r, 0.5) ? 1 : -1;
  d.bent = chance(r, 0.5) ? 1 : -1;
  nv.manner = d.manner;
  nv.died = c.time;
  nv.burst_part = d.weak;
  nv.pulling = true;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    const Solid& s = c.body->part[i];
    Muscle& m = nv.muscle[i];
    m = Muscle{};
    m.now = m.want = c.joint[i].angle;
    // What it carries: dropped as the hand opens, now and then held to the end.
    if (s.tissue == Tissue::gear && s.parent >= 0 &&
        c.body->part[static_cast<size_t>(s.parent)].kind == PartKind::hand)
      m.hold_s = chance(r, d.manner == Manner::topple ? 0.6 : 0.12) ? 0 : range(r, 0.06, 0.45);
    if (s.parent < 0 || s.muscle <= 0) continue;
    const Aim a = c.body->stands ? aim_of(c, d, s) : beast_aim(c, d, s);
    m.from = a.tone;
    m.hold_s = a.hold_s;
    m.fade_s = std::max(a.fade_s, 0.02);
    m.reach_s = std::max(a.reach_s, 0.02);
    const double mirror = s.side < 0 ? -1 : 1;
    if (a.flex != kKeep) m.want[0] = a.flex * kRad;
    if (a.side != kKeep) m.want[1] = a.side * mirror * kRad;
    // Metal does not go slack at once: its motors run down together.
    if (s.tissue == Tissue::machine) m.fade_s = std::max(m.fade_s, 0.5), m.hold_s += 0.1;
  }
  // The twitches: most bodies, not all. Sooner over than a real body's six seconds: whoever killed
  // it looks for two or three.
  const double hurt_head =
      head(c.body->part[static_cast<size_t>(std::max(part, 0))].kind) ? 1.4 : 1;
  nv.twitch_force = chance(r, 0.8) ? range(r, 0.08, 0.20) * hurt_head : 0;
  nv.twitch_next = c.time + range(r, 0.6, 1.7);
  nv.twitch_end = nv.twitch_next + range(r, 0.8, 3.2) * hurt_head;
  nv.burst_left = 0;
  nv.breath_at = chance(r, 0.45) && hurt_head == 1 ? c.time + range(r, 1.4, 2.6) : 0;
}

void run_nerves(Corpse& c, double dt) {
  Nerves& nv = c.nerves;
  if (nv.manner == Manner::none) return;
  core::Rng& r = c.rng;
  const double t = c.time - nv.died;
  if (nv.pulling) {
    if (nv.manner == Manner::reel && c.body->stands) catch_step(c, t);
    bool any = false;
    for (size_t i = 1; i < static_cast<size_t>(c.parts); ++i) {
      Muscle& m = nv.muscle[i];
      if (c.body->part[i].tissue == Tissue::gear && m.hold_s > 0) {
        if (t >= m.hold_s) m.hold_s = 0, tear(c, static_cast<int32_t>(i));
        any = any || m.hold_s > 0;
      }
      if (m.from <= 0) continue;
      const double gone = (t - m.hold_s) / m.fade_s;
      m.tone = gone <= 0 ? m.from : gone >= 1 ? 0 : m.from * (1 - gone) * (1 - gone);
      any = any || m.tone > 0;
      const double k = detail::ramp(0, m.reach_s, t);
      if (nv.manner != Manner::reel || !c.body->stands || !leg(c.body->part[i].kind))
        for (size_t a = 0; a < 3; ++a) {
          const double to = m.want[a];
          m.now[a] += (to - m.now[a]) * std::min(1.0, k * dt / (0.25 * m.reach_s));
        }
      // A dying muscle holds and gives; it does not lift. Once it has pulled where it wanted it
      // takes whatever bend the body's weight puts on it as its own, so nobody who has gone down
      // gets up again. A stiff body is the one that does not give.
      if (nv.manner != Manner::topple && t > m.reach_s)
        for (size_t a = 0; a < 3; ++a)
          m.want[a] = m.now[a] += (c.joint[i].angle[a] - m.now[a]) * std::min(1.0, dt / 0.08);
    }
    nv.pulling = any;
  }
  for (size_t i = 1; i < static_cast<size_t>(c.parts); ++i) {
    Muscle& m = nv.muscle[i];
    if (m.jerk != 0 && c.time >= m.jerk_until) m.jerk = m.jerk_side = 0;
  }
  if (nv.twitch_force > 0 && c.time >= nv.twitch_next && c.time < nv.twitch_end) {
    if (nv.burst_left <= 0) {
      nv.burst_left = core::int_in(r, 1, 4);
      nv.burst_part = pick_jerk(c);
    }
    const double left = (nv.twitch_end - c.time) / (nv.twitch_end - nv.died);
    jerk(c, nv.burst_part, nv.twitch_force * range(r, 0.5, 1.3) * (0.2 + 1.0 * left),
         range(r, 0.05, 0.13));
    --nv.burst_left;
    nv.twitch_next =
        c.time + (nv.burst_left > 0 ? range(r, 0.10, 0.34) : range(r, 0.3, 1.3) / (0.35 + left));
    if (nv.burst_left > 0 && chance(r, 0.25)) nv.burst_part = pick_jerk(c);
  }
  nv.breath = 0;
  if (nv.breath_at > 0 && c.time > nv.breath_at) {
    const double b = c.time - nv.breath_at;
    // In through a second, out through two and past where it began.
    nv.breath = b < 1   ? detail::ramp(0, 1, b)
                : b < 3 ? 1 - 1.25 * detail::ramp(1, 3, b)
                : b < 4 ? -0.25 * (1 - detail::ramp(3, 4, b))
                        : 0;
  }
}

void torn_nerves(Corpse& c, int32_t part) {
  // Everything below the tear loses its nerve at once, and jerks once for it.
  std::array<bool, kMostParts> below{};
  for (int32_t i = part; i < c.parts; ++i) {
    const auto k = static_cast<size_t>(i);
    const int32_t up = c.body->part[k].parent;
    below[k] = i == part || (up >= part && below[static_cast<size_t>(up)] && !c.joint[k].torn);
    if (!below[k]) continue;
    Muscle& m = c.nerves.muscle[static_cast<size_t>(i)];
    m.from = m.tone = 0;
    if (i == part || c.body->part[static_cast<size_t>(i)].muscle <= 0) continue;
    if (chance(c.rng, 0.7)) jerk(c, i, range(c.rng, 0.15, 0.45), range(c.rng, 0.08, 0.22));
  }
}

}  // namespace ge::ragdoll
