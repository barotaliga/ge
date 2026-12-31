// The spirits of rtcw_spirits.hpp: their rounds about the caller, the letting loose, the hunt.
//
// ge:summary The spirits' rounds by the clock, when one is let loose, how it steers at its prey
// ge:keywords rtcw rtcw_spirits spirit ghost skull circle hunt steer wall touch ribbon
// ge:skill render
// ge:test tests/rtcw_spirits_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_spirits.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace {

namespace core = ge::core;
namespace g3 = ge::gen3;
using Vec = RtcwSpirits::Vec;

// How a caller's four move; ms and units.
struct Manner {
  int32_t in_ms, lay_ms;
  double round_least, round_most;
  float near, far;
  float wide;         // their ribbons
  int32_t apart_ms;   // between two let loose
  float towards;      // how nearly at the prey one must fly to be
  float size, sinks;  // the model's, and how far under its place it hangs
  bool backwards;     // the model looks behind it
  bool darkens;       // whoever one reaches gasps and sees nothing for a moment
  float gloom;        // how far the dark round their caller reaches
  const char *cry, *hum;
  bool cries_on;  // the cry is the caller's own, not the place's
};
constexpr Manner kSkulls{1200,
                         50,
                         3000,
                         4000,
                         16,
                         40,
                         14,
                         2000,
                         0.6f,
                         0.35f,
                         3.5f,
                         true,
                         false,
                         300,
                         "sound/zombie/attack/spirit_start.wav",
                         "sound/zombie/attack/spirit_loop.wav",
                         false};
constexpr Manner kGhosts{2000,
                         25,
                         6000,
                         10000,
                         50,
                         100,
                         30,
                         1000,
                         0.4f,
                         1,
                         0,
                         false,
                         true,
                         500,
                         "helgaSpiritStartSound",
                         "sound/beast/tortured_souls_loop.wav",
                         true};
constexpr Manner kWarriors{
    2000, 25, 1, 1,     0,    0, 30,      0,
    0,    1,  0, false, true, 0, nullptr, "sound/zombie/attack/spirit_loop.wav",
    false};

constexpr int32_t kOutMs = 2000, kStepMs = 25;
constexpr float kPoint = 0.1f;  // what a ribbon narrows to
constexpr float kPale = 0.3f, kHalfSeen = 0.5f, kLeastPace = 300;

const Manner& manner_of(RtcwSpiritKind kind) {
  return kind == RtcwSpiritKind::kSkull   ? kSkulls
         : kind == RtcwSpiritKind::kGhost ? kGhosts
                                          : kWarriors;
}

float part_of(int32_t past, int32_t whole) {
  return std::clamp(static_cast<float>(past) / static_cast<float>(whole), 0.0f, 1.0f);
}
float dot(const Vec& a, const Vec& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec less(const Vec& a, const Vec& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec along(const Vec& from, const Vec& way, float by) {
  return {from[0] + way[0] * by, from[1] + way[1] * by, from[2] + way[2] * by};
}
float length(const Vec& v) { return std::sqrt(dot(v, v)); }
Vec unit(const Vec& v) {
  const float far = length(v);
  return far > 0 ? Vec{v[0] / far, v[1] / far, v[2] / far} : v;
}
void lay(RtcwTrails& trails, int32_t* ribbon, const Vec& at, const RtcwRibbon::Joint& joint) {
  const float place[3] = {at[0], at[1], at[2]};
  add_rtcw_joint(trails, ribbon, place, joint, RtcwRibbonLook::kSpirit);
}

RtcwSpirits::Shown shown_at(RtcwSpiritKind kind, const Vec& at, const Vec& way, float roll,
                            float strength) {
  const Manner& how = manner_of(kind);
  const float turned = how.backwards ? -1.0f : 1.0f;
  const Vec ahead{way[0] * turned, way[1] * turned, way[2] * turned};
  constexpr double kDegrees = 180 / std::numbers::pi;
  const auto flat = std::sqrt(static_cast<double>(ahead[0] * ahead[0] + ahead[1] * ahead[1]));
  const float angles[3] = {static_cast<float>(-core::libm::atan2(ahead[2], flat) * kDegrees),
                           static_cast<float>(core::libm::atan2(ahead[1], ahead[0]) * kDegrees),
                           roll};
  RtcwSpirits::Shown s{.kind = kind, .axes = g3::figure_axes(angles), .strength = strength};
  for (size_t i = 0; i < 3; ++i) s.at[i] = at[i];
  for (auto& axis : s.axes)
    for (float& c : axis) c *= how.size;
  return s;
}

struct Step {
  RtcwSpirits& spirits;
  const RtcwSpiritsTold& told;
  core::Rng& dice;
  const RtcwSpiritSweep& sweep;
  RtcwTrails& trails;
  int32_t now = 0;

  Vec prey(const RtcwHaunt& h) const {
    return h.after_viewer ? told.eye : Vec{h.prey[0], h.prey[1], h.prey[2]};
  }
  bool in_wall(const Vec& at) const { return sweep(at, at, false).stuck; }
  void renew(RtcwSpirits::Soul& soul, const Manner& how, int32_t since_ms) {
    soul = {.gone = false,
            .since_ms = since_ms,
            .round_ms = static_cast<int32_t>(core::range(dice, how.round_least, how.round_most)),
            .breath_ms = static_cast<int32_t>(core::range(dice, 2400, 2900))};
  }
  void circle(RtcwSpirits::Ring& ring, int32_t at_ms);
  void draw_ring(RtcwSpirits::Ring& ring);
  void darken(const RtcwSpirits::Ring& ring);
  void cry(RtcwSpirits::Ring& ring) const;
  void ring_frame(const RtcwHaunt& haunt);
  void open(const RtcwGate& gate);
  bool hunt(RtcwSpirits::Loose& one);
  bool steer(RtcwSpirits::Loose& one, const Vec& prey, const Vec& to_prey) const;
  void shy(RtcwSpirits::Loose& one, const Vec& prey, const Vec& to_prey, float pace) const;
};

// Where the soul of row `row` is about its caller at `at_ms`, `grown` 0 .. 1 of the way out.
Vec round_place(const RtcwSpirits::Soul& soul, const Manner& how, size_t row, int32_t at_ms,
                float grown, bool calls) {
  constexpr int32_t kRiseMs = 3000;
  constexpr float kMiddle = 12, kRise = 36, kLow = 32, kDrawnIn = 4;
  const auto turn = [&](int32_t round) {
    const int32_t past = (at_ms + round * static_cast<int32_t>(row) / 4) % round;
    return 2 * std::numbers::pi * past / round;
  };
  const auto wave = [](double at) { return static_cast<float>(core::libm::sin(at)); };
  float out = how.near + wave(turn(soul.breath_ms)) * (how.far - how.near);
  float reach = 1;
  if (calls) {
    reach = 0.5f + 0.5f * grown;
  } else {
    const float drawn = (1 - grown) * (1 - grown);
    out = drawn * kDrawnIn + (1 - drawn) * out;
  }
  const double about = turn(soul.round_ms);
  return {reach * out * wave(about), reach * out * static_cast<float>(core::libm::cos(about)),
          kMiddle + kRise * reach * wave(turn(kRiseMs)) - (1 - grown) * kLow};
}

void Step::circle(RtcwSpirits::Ring& ring, int32_t at_ms) {
  const Manner& how = manner_of(ring.told.kind);
  bool any = false;
  for (size_t n = 0; n < ring.souls.size(); ++n) {
    RtcwSpirits::Soul& soul = ring.souls[n];
    if (soul.gone) renew(soul, how, now - how.lay_ms);
    float grown = part_of(now - soul.since_ms, how.in_ms);
    if (!ring.calls) {
      grown = 1 - static_cast<float>(now - ring.last_ms) / static_cast<float>(kOutMs);
      if (grown < 0) {
        soul.gone = true;
        continue;
      }
    }
    any = true;
    const Vec off = round_place(soul, how, n, at_ms, grown, ring.calls);
    const Vec at = along(off, {ring.told.at[0], ring.told.at[1], ring.told.at[2]}, 1);
    if (!ring.calls && in_wall(at)) {
      soul.gone = true;
      continue;
    }
    const Vec moved = less(at, soul.at);
    soul.pace = length(moved) * 1000 / static_cast<float>(how.lay_ms);
    soul.way = unit(moved);
    soul.at = at;
    lay(trails, &soul.ribbon, at,
        {.for_ms = 1200,
         .wide = (0.5f + 0.5f * grown) * how.wide,
         .widened = kPoint,
         .strength = kPale * grown});
  }
  ring.laid_ms = at_ms;
  if (!any) ring.over = true;
}

// The four as they stand, one of them let loose when it may be.
void Step::draw_ring(RtcwSpirits::Ring& ring) {
  const Manner& how = manner_of(ring.told.kind);
  for (RtcwSpirits::Soul& soul : ring.souls) {
    if (soul.gone || soul.ribbon < 0) continue;
    const float grown =
        ring.calls ? part_of(now - soul.since_ms, how.in_ms)
                   : 1 - static_cast<float>(now - ring.last_ms) / static_cast<float>(kOutMs);
    if (grown < 0) {
      soul.gone = true;
      continue;
    }
    const bool may =
        grown >= 1 && (spirits.loosed_ms > now || now - spirits.loosed_ms > how.apart_ms);
    const Vec to_prey = unit(less(prey(ring.told), soul.at));
    if (may && (dot(soul.way, to_prey) > how.towards || ring.told.dead) && !in_wall(soul.at)) {
      RtcwSpirits::Loose& one = spirits.loose.emplace_back();
      one.caller = ring.told.entity, one.kind = ring.told.kind;
      one.number = ++spirits.loosed;
      one.since_ms = one.moved_ms = now;
      one.until_ms = now + 5000;
      one.grown = true;
      one.at = soul.at, one.way = soul.way;
      one.rate = along({}, soul.way, std::max(soul.pace, kLeastPace));
      one.ribbon = soul.ribbon;
      spirits.loosed_ms = now;
      soul.gone = true;
      continue;
    }
    spirits.shown.push_back(shown_at(ring.told.kind, soul.at, soul.way, 0, kHalfSeen * grown));
  }
}

// It comes and goes with the calling, whatever becomes of the four.
void Step::darken(const RtcwSpirits::Ring& ring) {
  constexpr float kDeepest = 0.7f;
  const Manner& how = manner_of(ring.told.kind);
  const float grown = ring.calls ? part_of(now - ring.told.called_ms, how.in_ms)
                                 : 1 - part_of(now - ring.last_ms, kOutMs);
  if (grown <= 0) return;
  RtcwSpirits::Gloom& g = spirits.glooms.emplace_back(
      RtcwSpirits::Gloom{.reach = how.gloom, .depth = kDeepest * grown});
  std::copy_n(ring.told.at, 3, g.at);
}

void Step::cry(RtcwSpirits::Ring& ring) const {
  if (now <= ring.cries_ms) return;
  const Manner& how = manner_of(ring.told.kind);
  if (how.cry == nullptr) return;
  spirits.heard.push_back({.name = how.cry,
                           .at = {ring.told.at[0], ring.told.at[1], ring.told.at[2]},
                           .entity = how.cries_on ? ring.told.entity : -1});
  ring.cries_ms = now + static_cast<int32_t>(core::range(dice, 300, 1400));
}

void Step::ring_frame(const RtcwHaunt& haunt) {
  RtcwSpirits::Ring& ring = spirits.rings[haunt.entity];
  ring.told = haunt;
  if (now < haunt.called_ms) return;
  const Manner& how = manner_of(haunt.kind);
  if (haunt.calls) {
    if (!ring.calls) {
      ring.laid_ms = ring.cries_ms = now;
      for (RtcwSpirits::Soul& soul : ring.souls) renew(soul, how, haunt.called_ms);
    }
    ring.calls = true, ring.over = false;
    ring.last_ms = now;
  } else {
    if (haunt.busy || ring.over) return;
    ring.calls = false;
  }
  // A long pause is not made up for.
  ring.laid_ms = std::max(ring.laid_ms, now - 1000);
  for (int32_t t = ring.laid_ms + how.lay_ms; t <= now; t += how.lay_ms) circle(ring, t);
  draw_ring(ring);
  darken(ring);
  if (ring.calls) cry(ring);
}

void Step::open(const RtcwGate& gate) {
  constexpr float kPace = 350;
  RtcwSpirits::Ring& ring = spirits.rings[gate.haunt.entity];
  ring.told = gate.haunt;
  if (ring.opened == gate.turn) return;
  ring.opened = gate.turn;
  RtcwSpirits::Loose& one = spirits.loose.emplace_back();
  one.caller = gate.haunt.entity, one.kind = gate.haunt.kind;
  one.number = ++spirits.loosed;
  one.since_ms = one.moved_ms = now;
  one.until_ms = now + 6000;
  std::ranges::copy(gate.haunt.at, one.at.begin());
  one.way = unit(less(prey(gate.haunt), one.at));
  one.rate = along({}, one.way, kPace);
}

// While walls hide the prey, it turns from the one it would fly into within a second.
void Step::shy(RtcwSpirits::Loose& one, const Vec& prey, const Vec& to_prey, float pace) const {
  if (sweep(one.at, prey, false).part >= 1) return;
  const Vec ahead = along(one.at, one.rate, 1);
  if (length(less(prey, one.at)) <= length(less(ahead, one.at))) return;
  const RtcwSpiritMet met = sweep(one.at, ahead, false);
  if (met.part >= 1 || dot(to_prey, unit(one.rate)) <= 0.7f) return;
  const float hard = (1 - met.part) * 10 * static_cast<float>(kStepMs) / 1000;
  const Vec turned = along({}, unit(along(one.rate, met.normal, hard * pace)), pace);
  if (dot(to_prey, unit(turned)) > 0.2f) one.rate = turned;
}

// What it hunts is aimed at a little beside: two slow swings along each axis, 12 units at most.
void waver(Vec& aim, int32_t since_ms, int32_t now) {
  struct Swings {
    double quick, slow;  // radians a second
  };
  constexpr std::array<Swings, 3> kAlong{{{22.8, 2.8}, {26.5, 2.1}, {25.1, 4.7}}};
  constexpr double kHalf = 6;
  const double s = (static_cast<double>(now) + since_ms) / 1000;
  for (size_t i = 0; i < aim.size(); ++i)
    aim[i] += static_cast<float>(
        kHalf * (core::libm::sin(s * kAlong[i].quick) + core::libm::sin(s * kAlong[i].slow)));
}

// How far one flying `way` leans, degrees, when its speed turns by `turn`: sharp turns only.
float lean_of(const Vec& way, const Vec& turn) {
  constexpr float kSharp = 40, kMost = 80;
  const Vec left = unit({-way[1], way[0], 0});
  const float swung = dot(left, turn);
  const float over = std::max(std::fabs(swung) - kSharp, 0.0f) / 2;
  return std::copysign(std::min(over, kMost), -swung);
}

// Bent towards its prey at the pace it has; false: it hangs still, and is gone.
bool Step::steer(RtcwSpirits::Loose& one, const Vec& prey, const Vec& to_prey) const {
  constexpr float kBend = 0.125f;  // of its pace, each step
  const float pace = length(one.rate);
  one.rate = along({}, unit(along(one.rate, to_prey, kBend * pace)), pace);
  if (length(one.rate) < 1) return false;
  shy(one, prey, to_prey, pace);
  return true;
}

// One let loose moved on to now; false: it is gone.
bool Step::hunt(RtcwSpirits::Loose& one) {
  constexpr float kReach = 24;
  constexpr int32_t kHurtMs = 100, kGrowMs = 2000;
  if (now >= one.until_ms) return false;
  const RtcwHaunt& caller = spirits.rings[one.caller].told;
  const bool through = one.kind == RtcwSpiritKind::kWarrior;
  Vec at_prey = prey(caller);
  waver(at_prey, one.since_ms, now);
  const int32_t fades = one.until_ms - kOutMs;
  one.moved_ms = std::max(one.moved_ms, now - 1000);
  for (int32_t t = one.moved_ms + kStepMs; t <= now; t += kStepMs) {
    // In its last seconds the ribbon and the harm begin again from nothing.
    const float alive = t > fades   ? part_of(t - fades, kOutMs)
                        : one.grown ? 1.0f
                                    : part_of(now - one.since_ms, kGrowMs);
    const Vec next = along(one.at, one.rate, static_cast<float>(kStepMs) / 1000);
    const RtcwSpiritMet met = sweep(one.at, next, true);
    if (!through && (met.stuck || met.part < 1)) return false;
    one.at = next;
    if (!through)
      lay(trails, &one.ribbon, one.at,
          {.for_ms = 600,
           .wide = manner_of(one.kind).wide,
           .widened = kPoint,
           .strength = kPale * alive});
    const Vec off = less(at_prey, one.at);
    if (alive > 0.5f && t - one.hurt_ms > kHurtMs && length(off) < kReach && !caller.dead) {
      const bool darkens = manner_of(one.kind).darkens;
      spirits.touches.push_back({one.caller, caller.prey_entity, darkens});
      if (darkens)
        spirits.heard.push_back(
            {.name = "helgaSpiritGasp", .at = at_prey, .entity = caller.prey_entity});
      one.hurt_ms = t;
    }
    const Vec before = one.rate;
    if (!steer(one, at_prey, unit(off))) return false;
    one.way = unit(before);
    const bool leans = one.kind != RtcwSpiritKind::kSkull;
    one.roll = leans ? lean_of(one.way, less(one.rate, before)) : 0;
    one.moved_ms = t;
  }
  Vec seen_at = one.at;
  seen_at[2] -= manner_of(one.kind).sinks;
  const float left = 1 - part_of(now - fades, kOutMs);
  if (left > 0.5f)
    spirits.hums.push_back({.name = manner_of(one.kind).hum,
                            .at = one.at,
                            .of = RtcwHummer::kSpirit,
                            .cause = one.number});
  spirits.shown.push_back(
      shown_at(one.kind, seen_at, one.way, one.roll, through ? left : kHalfSeen * left));
  return true;
}

}  // namespace

void step_rtcw_spirits(RtcwSpirits& spirits, const RtcwSpiritsTold& told, int32_t now_ms,
                       ge::core::Rng& dice, const RtcwSpiritSweep& sweep, RtcwTrails& trails) {
  if (now_ms < spirits.now_ms) spirits = {};
  spirits.now_ms = now_ms;
  spirits.shown.clear();
  spirits.glooms.clear();
  spirits.touches.clear();
  spirits.heard.clear();
  spirits.hums.clear();
  Step step{spirits, told, dice, sweep, trails, now_ms};
  for (const RtcwHaunt& haunt : told.haunts) step.ring_frame(haunt);
  for (const RtcwGate& gate : told.gates) step.open(gate);
  std::erase_if(spirits.loose, [&step](RtcwSpirits::Loose& one) { return !step.hunt(one); });
}

}  // namespace shooters_edge::client
