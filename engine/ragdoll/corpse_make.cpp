// A corpse made and hurt: the parts' first speeds off the last two poses, the blow spread over
// them, and the joints it tears.
//
// - THE SPEEDS. A creature dies in the middle of something, and what it was doing goes on: each
//   part leaves with the speed and spin it had between the last two poses, on top of the whole
//   creature's. The poses are a game's animation, so both are held to what a living limb can do.
// - A BLOW on a part moves that part most and the ones it hangs on less with every joint between,
//   the way flesh under tension passes it on; all of it together is the push asked for, exactly.
//   A blast pushes every part by the side it shows it, so a hand and a foot fly faster than the
//   trunk, and it is that pull between them that takes them off.
// - A JOINT TEARS when the blow asks more of it than it can pass on: the speed its two sides are
//   told to part with, times the lighter side's weight, against its strength less its wear.
//
// ge:summary A corpse made from a pose, struck by a blow, burst and torn at its joints
// ge:keywords ragdoll make_corpse strike burst tear blow blast impulse spread strength wear island
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#include <algorithm>
#include <cmath>

#include "ragdoll/corpse.hpp"
#include "ragdoll/corpse_solve.hpp"
#include "ragdoll/turn.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

// The most a living limb moves by itself against its body, heights a second, and turns, rad/s.
constexpr double kLimbSpeed = 2.5, kLimbSpin = 9;
// The strength table's unit in the blows a game gives: a tear's pull over this is compared.
constexpr double kTearUnit = 0.5;
// A joint asked for this share of what it has left is torn but for a strip of skin.
constexpr double kHangs = 0.78;
// What a burst still asks of a joint when the one beside it has gone.
constexpr double kEased = 0.45;
// How much faster than the whole body a blow may send one light part of it.
constexpr double kMostKick = 1.7;

Vec3 capped(const Vec3& v, double most) {
  const double n = length(v);
  return n > most ? mul(v, most / n) : v;
}

void note(Corpse& c, const Event& e) {
  if (c.events_n < kMaxEvents) c.events[static_cast<size_t>(c.events_n++)] = e;
}

double apart(const Solid& a, const FleshPart& fa, const Solid& b, const FleshPart& fb) {
  // The two rods' overlap, for pairs that begin inside each other: sampled along both.
  const double ra = 0.85 * std::min(a.half.x, a.half.z), rb = 0.85 * std::min(b.half.x, b.half.z);
  const double la = std::max(a.half.y - ra, 0.0), lb = std::max(b.half.y - rb, 0.0);
  double best = 1e30;
  for (int32_t i = -2; i <= 2; ++i)
    for (int32_t k = -2; k <= 2; ++k) {
      const Vec3 p = add(fa.at.p, turn_vec(fa.at.q, {0, la * i / 2, 0}));
      const Vec3 q = add(fb.at.p, turn_vec(fb.at.q, {0, lb * k / 2, 0}));
      best = std::min(best, length(sub(p, q)));
    }
  return best - ra - rb;
}

// Joints between parts `a` and `b`, up to `most`.
int32_t joints_between(const Physique& f, int32_t a, int32_t b, int32_t most) {
  std::array<int32_t, kMostParts> up{};
  up.fill(-1);
  int32_t d = 0;
  for (int32_t i = a; i >= 0; i = f.part[static_cast<size_t>(i)].parent)
    up[static_cast<size_t>(i)] = d++;
  d = 0;
  for (int32_t i = b; i >= 0; i = f.part[static_cast<size_t>(i)].parent, ++d)
    if (up[static_cast<size_t>(i)] >= 0) return std::min(most, d + up[static_cast<size_t>(i)]);
  return most;
}

int32_t nearest_part(const Corpse& c, const Vec3& at) {
  int32_t best = 0;
  double least = 1e300;
  for (int32_t i = 0; i < c.parts; ++i) {
    const Solid& s = c.body->part[static_cast<size_t>(i)];
    if (s.tissue == Tissue::gear) continue;
    const Vec3 l = unturn_vec(c.part[static_cast<size_t>(i)].at.q,
                              sub(at, c.part[static_cast<size_t>(i)].at.p));
    const Vec3 out{std::max(std::fabs(l.x) - s.half.x, 0.0),
                   std::max(std::fabs(l.y) - s.half.y, 0.0),
                   std::max(std::fabs(l.z) - s.half.z, 0.0)};
    const double d = dot(out, out) + 1e-3 * dot(l, l);
    if (d < least) least = d, best = i;
  }
  return best;
}

void islands(Corpse& c) {
  for (int32_t i = 0; i < c.parts; ++i) {
    const auto k = static_cast<size_t>(i);
    const int32_t up = c.body->part[k].parent;
    c.island[k] = up < 0 || c.joint[k].torn ? i : c.island[static_cast<size_t>(up)];
  }
}

// The weight on part `i`'s side of its joint.
double hung_mass(const Corpse& c, size_t i) {
  double m = 0;
  for (size_t k = i; k < static_cast<size_t>(c.parts); ++k) {
    int32_t u = static_cast<int32_t>(k);
    while (u > static_cast<int32_t>(i) && !c.joint[static_cast<size_t>(u)].torn)
      u = c.body->part[static_cast<size_t>(u)].parent;
    if (u == static_cast<int32_t>(i)) m += c.body->part[k].mass;
  }
  return m;
}

double piece_mass(const Corpse& c, int32_t root) {
  double m = 0;
  for (size_t k = 0; k < static_cast<size_t>(c.parts); ++k)
    if (c.island[k] == root) m += c.body->part[k].mass;
  return m;
}

void tear_what_must(Corpse& c) {
  for (size_t i = 1; i < static_cast<size_t>(c.parts); ++i) {
    const Solid& s = c.body->part[i];
    if (s.parent < 0 || c.joint[i].torn) continue;
    const FleshPart& up = c.part[static_cast<size_t>(s.parent)];
    const FleshPart& me = c.part[i];
    const Vec3 a = speed_at(up, turn_vec(up.at.q, s.at_parent));
    const Vec3 b = speed_at(me, turn_vec(me.at.q, s.at_self));
    const double mine = hung_mass(c, i), all = piece_mass(c, c.island[i]);
    const double pull = length(sub(b, a)) / c.height * mine * (all - mine) / std::max(all, 1e-9);
    const double left = kTearUnit * s.strength * (1 - c.joint[i].wear);
    if (pull > left)
      tear(c, static_cast<int32_t>(i));
    else if (pull > kHangs * left)
      hang(c, static_cast<int32_t>(i));
  }
}

}  // namespace

Corpse make_corpse(const Physique& body, std::span<const Placed> now,
                   std::span<const Placed> before, double dt, const Vec3& velocity, uint32_t seed) {
  Corpse c;
  c.body = &body;
  c.parts = body.parts;
  c.height = body.height;
  c.rng = core::make_rng(seed);
  const auto n = static_cast<size_t>(c.parts);
  const bool moved = before.size() >= n && dt > 1e-6;
  Vec3 drift{0, 0, 0};
  double all = 0;
  for (size_t i = 0; i < n; ++i) {
    FleshPart& f = c.part[i];
    f.at = now[i];
    if (moved) {
      f.v = mul(sub(now[i].p, before[i].p), 1 / dt);
      f.w = mul(turn_of(core::multiply(now[i].q, inverse(before[i].q))), 1 / dt);
      f.w = capped(f.w, kLimbSpin);
    }
    drift = mad(drift, f.v, body.part[i].mass);
    all += body.part[i].mass;
    c.landed_at[i] = -1;
  }
  drift = mul(drift, 1 / all);
  for (size_t i = 0; i < n; ++i) {
    // The animation's own drift is not the creature's: the game says how fast that went.
    c.part[i].v = add(capped(sub(c.part[i].v, drift), kLimbSpeed * c.height), velocity);
    c.clear_p[i] = c.part[i].at.p;
    for (size_t b = 0; b < kPartBalls; ++b) c.clear[i * kPartBalls + b] = c.part[i].at.p;
    const Solid& s = body.part[i];
    if (s.parent < 0) continue;
    const Quat base = core::multiply(c.part[static_cast<size_t>(s.parent)].at.q, s.neutral);
    Joint& j = c.joint[i];
    j.angle = joint_angles(core::multiply(inverse(base), c.part[i].at.q));
    for (size_t k = 0; k < 3; ++k) {
      j.spare_lo[k] = std::max(0.0, s.lo[k] - j.angle[k]);
      j.spare_hi[k] = std::max(0.0, j.angle[k] - s.hi[k]);
    }
    // The oval of the two swings (corpse_solve.cpp) has to hold the pose too.
    const double rx = j.angle[0] < 0 ? j.spare_lo[0] - s.lo[0] : s.hi[0] + j.spare_hi[0];
    const double rz = j.angle[1] < 0 ? j.spare_lo[1] - s.lo[1] : s.hi[1] + j.spare_hi[1];
    if (rx > 0 && rz > 0) {
      const double far =
          std::sqrt(j.angle[0] / rx * (j.angle[0] / rx) + j.angle[1] / rz * (j.angle[1] / rz));
      if (far > 1) {
        (j.angle[0] < 0 ? j.spare_lo[0] : j.spare_hi[0]) += rx * (far - 1);
        (j.angle[1] < 0 ? j.spare_lo[1] : j.spare_hi[1]) += rz * (far - 1);
      }
    }
  }
  islands(c);
  // Limbs that may meet: not neighbours, not two parts of the trunk, and nothing against gear.
  const auto trunk = [&](size_t i) {
    const PartKind k = body.part[i].kind;
    return k == PartKind::pelvis || k == PartKind::belly || k == PartKind::chest ||
           k == PartKind::body;
  };
  const auto far_limb = [&](size_t i) {
    const PartKind k = body.part[i].kind;
    return k == PartKind::forearm || k == PartKind::shin || k == PartKind::hand ||
           k == PartKind::foot || k == PartKind::thigh || k == PartKind::head ||
           k == PartKind::upper_arm || k == PartKind::limb || k == PartKind::tail;
  };
  for (size_t i = 0; i < n; ++i)
    for (size_t k = i + 1; k < n; ++k) {
      if (c.pairs >= kMaxPairs) break;
      const Solid &a = body.part[i], &b = body.part[k];
      if (a.tissue == Tissue::gear || b.tissue == Tissue::gear) continue;
      if (b.parent == static_cast<int32_t>(i) || a.parent == static_cast<int32_t>(k)) continue;
      if (!((trunk(i) && far_limb(k)) || (trunk(k) && far_limb(i)) ||
            (far_limb(i) && far_limb(k) && a.side != b.side)))
        continue;
      if (joints_between(body, static_cast<int32_t>(i), static_cast<int32_t>(k), 9) < 2) continue;
      // A foot meets a hand so seldom that nobody misses it.
      const bool small_a = a.kind == PartKind::hand || a.kind == PartKind::foot;
      const bool small_b = b.kind == PartKind::hand || b.kind == PartKind::foot;
      if (small_a && small_b) continue;
      const auto at = static_cast<size_t>(c.pairs);
      c.pair[at] = {static_cast<uint8_t>(i), static_cast<uint8_t>(k)};
      c.pair_spare[at] = std::max(0.0, -apart(a, c.part[i], b, c.part[k]));
      ++c.pairs;
    }
  return c;
}

void tear(Corpse& c, int32_t part) {
  const auto i = static_cast<size_t>(part);
  if (part <= 0 || part >= c.parts || c.body->part[i].parent < 0 || c.joint[i].torn) return;
  c.joint[i].torn = true;
  c.joint[i].hanging = false;
  c.joint[i].wear = 1;
  islands(c);
  const Solid& s = c.body->part[i];
  Event e;
  e.kind = s.tissue == Tissue::gear ? Event::let_go : Event::tore;
  e.part = part;
  e.at = add(c.part[i].at.p, turn_vec(c.part[i].at.q, s.at_self));
  e.normal = normalized(sub(e.at, c.part[i].at.p));
  e.speed = length(c.part[i].v);
  note(c, e);
  wake(c);
  if (s.tissue != Tissue::gear) torn_nerves(c, part);
}

void hang(Corpse& c, int32_t part) {
  const auto i = static_cast<size_t>(part);
  if (part <= 0 || part >= c.parts || c.body->part[i].parent < 0) return;
  Joint& j = c.joint[i];
  const Solid& s = c.body->part[i];
  const bool trunk =
      s.kind == PartKind::belly || s.kind == PartKind::chest || s.kind == PartKind::body;
  if (j.torn || j.hanging || trunk || s.tissue == Tissue::gear) return;
  j.hanging = true;
  j.wear = std::max(j.wear, 0.85);
  Event e;
  e.kind = Event::opened;
  e.part = part;
  e.at = add(c.part[i].at.p, turn_vec(c.part[i].at.q, s.at_self));
  e.normal = normalized(sub(e.at, c.part[i].at.p));
  e.speed = length(c.part[i].v);
  note(c, e);
  wake(c);
  torn_nerves(c, part);
}

void strike(Corpse& c, const Blow& blow) {
  if (c.parts <= 0) return;
  const auto n = static_cast<size_t>(c.parts);
  const Physique& f = *c.body;
  const int32_t hit = blow.part >= 0 && blow.part < c.parts ? blow.part : nearest_part(c, blow.at);
  const double size = length(blow.push);
  std::array<Vec3, kMostParts> share{};
  std::array<Vec3, kMostParts> where{};
  if (blow.kind == Blow::blast) {
    const double reach = blow.reach > 0 ? blow.reach : 2 * c.height;
    double sum = 0;
    for (size_t i = 0; i < n; ++i) {
      const Solid& s = f.part[i];
      Vec3 way = sub(c.part[i].at.p, blow.at);
      const double d = length(way);
      way = d > 1e-6 ? mul(way, 1 / d) : Vec3{0, 1, 0};
      // A blast lifts: what is over the ground beside it is pushed up from the ground too.
      way = normalized(add(way, {0, 0.25, 0}));
      const Vec3 l = unturn_vec(c.part[i].at.q, way);
      const double shows = std::fabs(l.x) * s.half.y * s.half.z +
                           std::fabs(l.y) * s.half.x * s.half.z +
                           std::fabs(l.z) * s.half.x * s.half.y;
      const double near = 1 / (0.35 + d / (0.5 * reach));
      share[i] = mul(way, shows * near * near);
      sum += length(share[i]);
      // It takes a part by its near side, a little off its middle: it tumbles.
      const Vec3 off{core::range(c.rng, -0.35, 0.35) * s.half.x,
                     core::range(c.rng, -0.35, 0.35) * s.half.y,
                     core::range(c.rng, -0.35, 0.35) * s.half.z};
      where[i] = turn_vec(c.part[i].at.q, off);
    }
    for (size_t i = 0; i < n; ++i) share[i] = mul(share[i], size / std::max(sum, 1e-12));
  } else if (size > 0) {
    double sum = 0;
    std::array<double, kMostParts> part_of{};
    for (size_t i = 0; i < n; ++i) {
      const int32_t d = joints_between(f, static_cast<int32_t>(i), hit, 12);
      double w = f.part[i].mass;
      for (int32_t k = 0; k < d; ++k) w *= 0.52;
      if (f.part[i].tissue == Tissue::gear) w *= 0.3;
      part_of[i] = c.island[i] == c.island[static_cast<size_t>(hit)] ? w : 0;
      sum += part_of[i];
    }
    for (size_t i = 0; i < n; ++i) share[i] = mul(blow.push, part_of[i] / std::max(sum, 1e-12));
    const Solid& s = f.part[static_cast<size_t>(hit)];
    const FleshPart& p = c.part[static_cast<size_t>(hit)];
    // Where it struck, no further out than the part is.
    where[static_cast<size_t>(hit)] = capped(sub(blow.at, p.at.p), 0.8 * s.reach);
  }
  // No part is thrown much faster than the whole: what a light one cannot take, all take.
  Vec3 left{0, 0, 0};
  double taken_by = 0;
  const auto takes = [&](size_t i) {
    return blow.kind == Blow::blast || c.island[i] == c.island[static_cast<size_t>(hit)];
  };
  for (size_t i = 0; i < n; ++i) {
    if (!takes(i)) continue;
    const Vec3 kick = capped(mul(share[i], f.part[i].inv_mass), kMostKick * size);
    left = add(left, sub(share[i], mul(kick, f.part[i].mass)));
    taken_by += f.part[i].mass;
  }
  left = mul(left, 1 / taken_by);
  for (size_t i = 0; i < n; ++i) {
    const Solid& s = f.part[i];
    const Vec3 kick =
        add(capped(mul(share[i], s.inv_mass), kMostKick * size), takes(i) ? left : Vec3{0, 0, 0});
    c.part[i].v = add(c.part[i].v, kick);
    const Vec3 turn = spun(s, c.part[i].at.q, cross(where[i], mul(kick, s.mass)));
    c.part[i].w = add(c.part[i].w, capped(turn, 14));
  }
  // What it does to the joints by it.
  if (blow.harm > 0) {
    for (size_t i = 1; i < n; ++i) {
      if (f.part[i].parent < 0) continue;
      const Vec3 at = add(c.part[i].at.p, turn_vec(c.part[i].at.q, f.part[i].at_self));
      const double d = length(sub(at, blow.at)) / c.height;
      const double near = blow.kind == Blow::blast ? 1 / (1 + 2 * d) : detail::ramp(0.22, 0.02, d);
      c.joint[i].wear = std::min(1.0, c.joint[i].wear + blow.harm * near);
    }
  }
  if (c.nerves.manner == Manner::none) begin_dying(c, blow, hit);
  tear_what_must(c);
  wake(c);
}

void burst(Corpse& c, const Vec3& at, const Vec3& push, double force) {
  if (c.nerves.manner == Manner::none) {
    Blow b;
    b.kind = Blow::blast;
    b.at = at;
    begin_dying(c, b, nearest_part(c, at), Manner::thrown);
  }
  const auto n = static_cast<size_t>(c.parts);
  // Every joint is asked for its share, the nearer the more and never two bodies the same. The
  // one with the least to spare goes first, and the joints beside it are eased by it: what hangs
  // on nothing is not pulled apart, so a leg that comes off is mostly still a leg.
  std::array<double, kMostParts> ask{};
  for (size_t i = 1; i < n; ++i) {
    const Solid& s = c.body->part[i];
    if (s.parent < 0 || c.joint[i].torn) continue;
    const Vec3 j = add(c.part[i].at.p, turn_vec(c.part[i].at.q, s.at_self));
    const double d = length(sub(j, at)) / c.height;
    // The more hangs on it the more it is asked: a leg goes at the hip sooner than its toes do.
    const double hung = std::sqrt(hung_mass(c, i) / 0.06);
    ask[i] = force * std::clamp(hung, 0.45, 1.35) * core::range(c.rng, 0.55, 1.5) / (0.6 + d) /
             std::max(s.strength * (1 - c.joint[i].wear), 1e-6);
  }
  for (;;) {
    size_t i = 1;
    for (size_t k = 1; k < n; ++k)
      if (ask[k] > ask[i]) i = k;
    if (i >= n || ask[i] <= 0) break;
    const auto part = static_cast<int32_t>(i);
    if (ask[i] > 1) {
      tear(c, part);
      for (size_t k = 1; k < n; ++k)
        if (c.body->part[k].parent == part || c.body->part[i].parent == static_cast<int32_t>(k))
          ask[k] *= c.body->part[k].tissue == Tissue::gear ? 1 : kEased;
    } else if (ask[i] > kHangs) {
      hang(c, part);
    } else {
      c.joint[i].wear = std::min(0.9, c.joint[i].wear + 0.5 * ask[i] * (1 - c.joint[i].wear));
    }
    ask[i] = 0;
  }
  Blow b;
  b.kind = Blow::blast;
  b.at = at;
  b.push = push;
  b.reach = 1.5 * c.height;
  strike(c, b);
  // Torn pieces part: each is thrown away from the middle of the burst with a spin of its own.
  for (size_t i = 0; i < n; ++i) {
    if (c.island[i] != static_cast<int32_t>(i)) continue;
    Vec3 middle{0, 0, 0};
    double m = 0;
    for (size_t k = i; k < n; ++k)
      if (c.island[k] == c.island[i]) {
        middle = mad(middle, c.part[k].at.p, c.body->part[k].mass);
        m += c.body->part[k].mass;
      }
    middle = mul(middle, 1 / m);
    Vec3 way = normalized(sub(middle, at));
    way = normalized(add(way, {core::range(c.rng, -0.5, 0.5), core::range(c.rng, 0.1, 0.9),
                               core::range(c.rng, -0.5, 0.5)}));
    const double fast =
        (1 + 0.4 * force) * c.height * core::range(c.rng, 0.5, 1.4) * (m > 0.4 ? 0.35 : 1);
    const Vec3 spin{core::range(c.rng, -7, 7), core::range(c.rng, -7, 7),
                    core::range(c.rng, -7, 7)};
    for (size_t k = i; k < n; ++k)
      if (c.island[k] == c.island[i]) {
        const Vec3 r = sub(c.part[k].at.p, middle);
        c.part[k].v = add(c.part[k].v, add(mul(way, fast), cross(spin, r)));
        c.part[k].w = add(c.part[k].w, spin);
      }
  }
}

void wake(Corpse& c) {
  c.asleep.fill(false);
  c.still_s.fill(0);
}

bool resting(const Corpse& c) {
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i)
    if (c.island[i] == static_cast<int32_t>(i) && !c.asleep[i]) return false;
  return true;
}

double liveliness(const Corpse& c) {
  double e = 0;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    const Solid& s = c.body->part[i];
    const Vec3 w = unturn_vec(c.part[i].at.q, c.part[i].w);
    e += s.mass * dot(c.part[i].v, c.part[i].v) + s.inertia.x * w.x * w.x +
         s.inertia.y * w.y * w.y + s.inertia.z * w.z * w.z;
  }
  return 0.5 * e / (c.height * c.height);
}

double energy(const Corpse& c, const Vec3& gravity) {
  const double g = length(gravity);
  if (g <= 0) return liveliness(c);
  double lifted = 0;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i)
    lifted -= c.body->part[i].mass * dot(c.part[i].at.p, gravity);
  return liveliness(c) * c.height / g + lifted / (g * c.height);
}

}  // namespace ge::ragdoll
