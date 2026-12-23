// The manners of dying, joint by joint. Each is a table of how strong a muscle group still is, how
// long it holds and how long it takes to let go; the chance in every number comes from the corpse's
// seed. A death differs from another only in which joints give first: the weight does the rest.
//
// What the numbers rest on: people filmed while they faint go down slack with the knees folding
// about as often as stiff with the legs straight, and are down in about a second either way.
//
// ge:summary Each manner of dying as how hard and how long every muscle group holds
// ge:keywords ragdoll nerves begin_dying run_nerves manner table tone hold fade let-go slack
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
using detail::length;

bool leg(PartKind k) { return k == PartKind::thigh || k == PartKind::shin || k == PartKind::foot; }
bool arm(PartKind k) {
  return k == PartKind::upper_arm || k == PartKind::forearm || k == PartKind::hand;
}
bool spine(PartKind k) { return k == PartKind::belly || k == PartKind::chest; }
bool head(PartKind k) { return k == PartKind::head || k == PartKind::neck || k == PartKind::jaw; }

// A muscle group's hold: how strong, how long, and how long it takes to let go.
struct Hold {
  double tone = 0, hold_s = 0, fade_s = 0.1;
};

// Once its head or its trunk has landed, whatever still holds is gone this much later, seconds.
constexpr double kLandedS = 0.2;

// The facts of a death the tables read.
struct Death {
  Manner manner;
  double hard = 0;   // the push, heights/s
  int32_t weak = 0;  // the side that gives way first
};

Hold hold_of(Corpse& c, const Death& d, const Solid& s) {
  core::Rng& r = c.rng;
  const PartKind k = s.kind;
  const bool first = s.side == d.weak;  // this limb goes before the other
  const double late = first ? 0 : range(r, 0.04, 0.14);
  switch (d.manner) {
    case Manner::drop:
      if (leg(k)) return {0.3, late, 0.10};
      if (spine(k)) return {0.3, range(r, 0.02, 0.10), 0.18};
      if (head(k)) return {0.2, 0, 0.06};
      return {0.15, 0, range(r, 0.05, 0.15)};
    case Manner::topple:
      // Stiff all through, and over in one piece; the arms are the last to give.
      if (arm(k)) return {0.9, range(r, 1.2, 1.8), range(r, 0.4, 0.9)};
      return {1, range(r, 0.9, 1.4), range(r, 0.4, 0.9)};
    case Manner::fold:
      // The waist and the hips first, so he bends round the wound; then the knees.
      if (spine(k)) return {0.25, 0, 0.12};
      if (k == PartKind::thigh) return {0.4, 0.02 + late, range(r, 0.10, 0.2)};
      if (leg(k)) return {0.8, 0.10 + late, range(r, 0.15, 0.3)};
      if (head(k)) return {0.3, 0, 0.15};
      return {0.5, range(r, 0.1, 0.5), 0.3};
    case Manner::buckle:
      if (leg(k) && first) return {0.05, 0, 0.05};
      if (leg(k)) return {0.85, range(r, 0.18, 0.35), 0.35};
      return {0.6, range(r, 0.3, 0.7), 0.4};
    case Manner::reel:
      // Driven over legs that still hold.
      if (leg(k)) return {0.9, range(r, 0.3, 0.55) + late, range(r, 0.15, 0.3)};
      if (spine(k)) return {0.6, range(r, 0.15, 0.4), 0.4};
      return {0.4, range(r, 0.1, 0.5), 0.3};
    case Manner::thrown:
      return {spine(k) ? 0.3 : 0.2 / (1 + 0.15 * d.hard), range(r, 0.05, 0.35), 0.3};
    case Manner::sag:
      // Strength runs out slowly: he sinks against it.
      if (leg(k)) return {0.6, 0.05 + late, range(r, 0.5, 0.9)};
      if (spine(k)) return {0.6, range(r, 0.2, 0.5), 0.7};
      if (head(k)) return {0.4, 0.05, 0.4};
      return {0.35, range(r, 0.1, 0.4), 0.5};
    case Manner::none:
      break;
  }
  return {};
}

// A beast on four legs, or three, or none: it keels over to one side, the legs on the other the
// last to give.
Hold beast_hold(Corpse& c, const Death& d, const Solid& s) {
  core::Rng& r = c.rng;
  const PartKind k = s.kind;
  const bool limb = leg(k) || arm(k) || k == PartKind::limb || k == PartKind::wing;
  const double hold = range(r, 0.22, 0.42), fade = range(r, 0.2, 0.4);
  if (d.manner == Manner::thrown) return {limb ? 0.2 : 0.35, hold, 0.3};
  if (d.manner == Manner::drop) {
    if (limb) return {0.25, s.side == d.weak ? 0.0 : range(r, 0.05, 0.14), 0.12};
    return {0.2, range(r, 0.02, 0.1), 0.15};
  }
  if (limb && d.manner == Manner::topple) return {1, range(r, 0.8, 1.4), fade};
  if (limb && s.side == d.weak) return {0.15, 0, 0.1};
  if (limb) return {1, hold, fade};
  return {0.5, hold, 0.4};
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
  const int32_t side = c.body->part[static_cast<size_t>(std::max(part, 0))].side;
  d.weak = side != 0 ? side : chance(r, 0.5) ? 1 : -1;
  nv.manner = d.manner;
  nv.died = c.time;
  nv.landed = -1;
  nv.holding = true;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    const Solid& s = c.body->part[i];
    Muscle& m = nv.muscle[i];
    m = Muscle{};
    // What it carries: dropped as the hand opens, now and then held to the end.
    if (s.tissue == Tissue::gear && s.parent >= 0 &&
        c.body->part[static_cast<size_t>(s.parent)].kind == PartKind::hand)
      m.hold_s = chance(r, d.manner == Manner::topple ? 0.6 : 0.12) ? 0 : range(r, 0.06, 0.45);
    if (s.parent < 0 || s.muscle <= 0) continue;
    const Hold a = c.body->stands ? hold_of(c, d, s) : beast_hold(c, d, s);
    m.from = a.tone;
    m.hold_s = a.hold_s;
    m.fade_s = std::max(a.fade_s, 0.02);
    // Metal does not go slack at once: its motors run down together.
    if (s.tissue == Tissue::machine) m.fade_s = std::max(m.fade_s, 0.5), m.hold_s += 0.1;
  }
}

void run_nerves(Corpse& c) {
  Nerves& nv = c.nerves;
  if (!nv.holding) return;
  const double t = c.time - nv.died;
  for (size_t i = 0; i < static_cast<size_t>(c.parts) && nv.landed < 0; ++i) {
    const PartKind k = c.body->part[i].kind;
    if (c.touching[i] && (spine(k) || head(k) || k == PartKind::pelvis)) nv.landed = c.time;
  }
  const double left = nv.landed < 0 ? 1 : std::max(0.0, 1 - (c.time - nv.landed) / kLandedS);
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
    m.tone *= left;
    any = any || m.tone > 0;
  }
  nv.holding = any;
}

void torn_nerves(Corpse& c, int32_t part) {
  // Everything below the tear loses its nerve at once.
  std::array<bool, kMostParts> below{};
  for (int32_t i = part; i < c.parts; ++i) {
    const auto k = static_cast<size_t>(i);
    const int32_t up = c.body->part[k].parent;
    below[k] = i == part || (up >= part && below[static_cast<size_t>(up)] && !c.joint[k].torn);
    if (below[k]) c.nerves.muscle[k].from = c.nerves.muscle[k].tone = 0;
  }
}

}  // namespace ge::ragdoll
