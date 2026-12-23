// Return to Castle Wolfenstein's lightning (rtcw_bolts.hpp).
//
// ge:summary Where lightning bolts end, frame by frame, and the jagged ribbons they are drawn as
// ge:keywords rtcw rtcw_bolts step_rtcw_bolts rtcw_shocked lightning tesla loper coil jagged fork
// ge:skill render
// ge:test tests/rtcw_bolts_test.cpp
#include "shooters_edge/rtcw/client/rtcw_bolts.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "gen3/figure.hpp"

namespace shooters_edge::client {

namespace {

namespace core = ge::core;
using V3 = std::array<float, 3>;
using End = RtcwBolts::End;

constexpr int32_t kShockedMs = 400;
constexpr int32_t kTries = 10;  // to find a wall, a bolt and a frame

V3 along(const V3& from, const V3& way, float far) {
  return {from[0] + way[0] * far, from[1] + way[1] * far, from[2] + way[2] * far};
}

float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

float far_apart(const V3& a, const V3& b) {
  const V3 d = along(a, b, -1);
  return static_cast<float>(std::sqrt(static_cast<double>(dot(d, d))));
}

V3 way_to(const V3& from, const V3& to) {
  const float far = far_apart(from, to);
  return far > 0 ? along({}, along(to, from, -1), 1 / far) : V3{};
}

float either(core::Rng& dice, float most) {
  return static_cast<float>(core::range(dice, -static_cast<double>(most), most));
}

V3 scatter(core::Rng& dice, const V3& about, float aside, float up) {
  return {about[0] + either(dice, aside), about[1] + either(dice, aside),
          about[2] + either(dice, up)};
}

V3 facing(const V3& angles) {
  const float turned[3] = {angles[0], angles[1], angles[2]};
  return ge::gen3::figure_axes(turned)[0];
}

struct Frame {
  RtcwBolts& bolts;
  const RtcwGlowEye& eye;
  int32_t now = 0;
  core::Rng& dice;
  const RtcwBoltSweep& sweep;
};

// A bolt keeps its shape while it stays: its own dice, thrown the same way every frame.
void run_bolt(Frame& f, const V3& from, const V3& to, float wide, bool fades, uint32_t shape,
              float bright = 1, int32_t forks = 2) {
  constexpr float kPieces = 11, kShortest = 8, kJag = 12;
  constexpr float kDrawn = 0.6f;  // the picture's own lightning is this narrow in it
  constexpr float kScales = 128, kNarrowest = 4, kStraightens = 0.3f;
  constexpr float kRuns = 20;  // its picture runs along it, so many units a second
  const float whole = far_apart(from, to);
  if (whole <= 0) return;
  core::Rng own = core::make_rng(shape);
  const auto pieces =
      static_cast<int32_t>(std::max(1.0f, whole / std::max(kShortest, whole / kPieces)));
  const float length = whole / static_cast<float>(pieces);
  const float picture = static_cast<float>(core::range(own, 15, 30));
  const float widest = wide * kDrawn;
  RtcwRibbon ribbon;
  ribbon.look = RtcwRibbonLook::kBolt;
  const V3 eye{f.eye.at[0], f.eye.at[1], f.eye.at[2]};
  V3 at = from;
  float run = kRuns * (1 - static_cast<float>(f.now % 1000) / 1000) / picture;
  for (int32_t n = 0; n <= pieces; ++n) {
    const float left = static_cast<float>(pieces - n) / static_cast<float>(pieces);
    const V3 last = at;
    at = along(from, along(to, from, -1), 1 - left);
    if (n > 0 && n < pieces) {
      const float jag = std::min(kJag, length * (left < kStraightens ? 0.05f : 0.25f));
      for (float& c : at) {
        const float side = either(own, 1);
        c += jag * (side < 0 ? std::min(side, -0.5f) : std::max(side, 0.5f));
      }
    }
    const float strength = fades ? bright * left : bright;
    const float seen = 0.5f + 0.5f * far_apart(at, eye) / kScales;
    const float across = std::clamp(widest * (0.5f + 0.5f * strength) * seen,
                                    std::min(kNarrowest, widest), 2 * widest);
    if (n > 0) run += far_apart(last, at) / (picture * across);
    RtcwRibbon::Joint& j = ribbon.joints.emplace_back();
    std::ranges::copy(at, std::begin(j.at));
    j.made_ms = f.now;
    j.along = run;
    j.wide = j.widened = across;
    j.strength = strength;
    // A bolt that dies away splits as it does.
    if (!fades || forks == 0 || left > 0.5f || left < 0.15f || core::range(own, 0, 1) < 0.6)
      continue;
    --forks;
    const float aside = 0.3f * whole * left;
    V3 tip = scatter(own, to, aside, aside);
    tip = along(at, along(tip, at, -1), static_cast<float>(core::range(own, 0.2, 0.9)));
    run_bolt(f, at, tip, wide, true, shape + 765, strength, 0);
  }
  f.bolts.ribbons.push_back(std::move(ribbon));
}

// The foes a gun reaches: in front of it, seen from its bearer, the nearest first.
void look_for_foes(Frame& f, const RtcwBoltSource& s, std::span<const RtcwBoltTarget> targets,
                   std::vector<End>& ends) {
  constexpr float kAhead = 0.8f;
  const V3 ahead = facing(s.angles);
  std::vector<std::pair<float, int32_t>> foes;
  for (const RtcwBoltTarget& t : targets) {
    const float far = far_apart(s.at, t.at);
    if (t.dead || t.entity == s.entity || t.team == s.team || far >= s.reach ||
        dot(ahead, way_to(s.body, t.at)) <= kAhead || f.sweep(s.body, t.at).part < 1)
      continue;
    foes.emplace_back(far, t.entity);
  }
  std::ranges::sort(foes);
  for (size_t n = 0; n < ends.size(); ++n) {
    const int32_t foe = n < foes.size() ? foes[n].second : -1;
    if (foe < 0 && ends[n].foe >= 0) ends[n].until_ms = f.now;  // it looks for a wall
    ends[n].foe = foe;
    if (foe >= 0) f.bolts.shocked[foe] = f.now;
  }
}

// A new end for a bolt on a wall `aim` comes to; false: none was found.
template <class Aim>
bool find_wall(Frame& f, const V3& from, int32_t stays_ms, const Aim& aim, End& end) {
  for (int32_t n = 0; n < kTries; ++n) {
    const V3 to = aim();
    const RtcwBoltMet met = f.sweep(from, to);
    if (met.part >= 1 || met.sky) continue;
    end = {.at = along(from, along(to, from, -1), met.part), .since_ms = f.now};
    end.until_ms = f.now + stays_ms - core::int_in(f.dice, 0, stays_ms / 2);
    return true;
  }
  end.until_ms = f.now;
  return false;
}

void throw_gun(Frame& f, const RtcwBoltSource& s, std::span<const RtcwBoltTarget> targets,
               RtcwBolts::Held& held) {
  constexpr int32_t kLooksMs = 200, kStaysMs = 3000;
  constexpr float kUp = 37, kAside = 45, kLeaves = 0.7f;  // degrees; the cosine it lets go at
  held.ends.resize(4);
  if (!held.looked || f.now - held.looked_ms > kLooksMs) {
    look_for_foes(f, s, targets, held.ends);
    held.looked = true;
    held.looked_ms = f.now;
  }
  const V3 ahead = facing(s.angles);
  for (size_t n = 0; n < held.ends.size(); ++n) {
    End& end = held.ends[n];
    const auto foe = std::ranges::find(targets, end.foe, &RtcwBoltTarget::entity);
    if (end.foe >= 0 && foe != targets.end() && !foe->dead) {
      end.at = scatter(f.dice, foe->at, 6, 20);
      end.at[2] -= 8;
    } else if (f.now >= end.until_ms || far_apart(s.at, end.at) > s.reach ||
               dot(ahead, way_to(s.at, end.at)) < kLeaves) {
      const auto aim = [&] {
        const V3 turned{s.angles[0] + either(f.dice, kUp), s.angles[1] + either(f.dice, kAside),
                        s.angles[2]};
        return along(s.at, facing(turned), kRtcwBoltReach / 2);
      };
      if (!find_wall(f, s.at, kStaysMs, aim, end)) continue;
      f.bolts.scorches.push_back({.at = end.at, .way = way_to(end.at, s.at)});
    }
    if (far_apart(s.at, end.at) > s.reach) continue;
    const auto row = static_cast<uint32_t>(n);
    const float wide =
        20 + 5 * static_cast<float>(n % 3) + static_cast<float>(core::range(f.dice, 0, 6));
    const int32_t at_once =
        1 + (f.now % static_cast<int32_t>((n + 2) * (n + 3)) + static_cast<int32_t>(n)) % 2;
    for (int32_t k = 0; k < at_once; ++k)
      run_bolt(f, s.at, end.at, wide, end.foe < 0, row * row * 3 + static_cast<uint32_t>(k) * 40);
  }
  // It lights what it is aimed at, but for a frame here and there, and now and then twice over.
  constexpr float kLit = 300;
  const int32_t flicker = f.now / 50 % (4 + f.now % 4);
  if (flicker == 1) return;
  const V3 to = along(s.at, ahead, kLit);
  const float part = f.sweep(s.at, to).part;
  RtcwTrailLight& light =
      f.bolts.lights.emplace_back(RtcwTrailLight{.colour = {0.2f, 0.6f, 1},
                                                 .reach = 256 + 600 * part,
                                                 .times = uint8_t(flicker == 0 ? 2 : 1)});
  std::ranges::copy(along(s.at, ahead, kLit * part), std::begin(light.at));
}

// How far a loper's lightning goes about it, and with how many bolts.
struct LoperStorm {
  float reach;
  size_t bolts;
};
constexpr LoperStorm kLoperIdles = {80, 3}, kLoperCharged = {360, 9};

// Its light goes from blue to nearly white and back.
void shine_loper(Frame& f, const RtcwBoltSource& s) {
  const auto swing = static_cast<float>(core::libm::sin(f.now));
  const float pale = 0.2f + 0.3f * std::fabs(swing);
  RtcwTrailLight& light =
      f.bolts.lights.emplace_back(RtcwTrailLight{.colour = {pale, 0.3f + 0.7f * pale, 1},
                                                 .reach = kLoperIdles.reach * (2.75f + swing / 4),
                                                 .times = 2});
  std::ranges::copy(s.at, std::begin(light.at));
}

// Whether `every_ms` are over since `last`, which then is now.
bool due(std::optional<int32_t>& last, int32_t now_ms, int32_t every_ms) {
  if (last && now_ms >= *last && now_ms - *last <= every_ms) return false;
  last = now_ms;
  return true;
}

constexpr const char* kStruckHeard = "sound/world/electrocute.wav";

// Its light when charged: how far it reaches at the least and the most, and how long it outlives
// it.
struct LoperCharge {
  float nearest = 450, farthest = 750;
  int32_t dies_ms = 400;
};
constexpr LoperCharge kCharge;

// What is left of its charge, 1 to 0.
float charge_left(RtcwBolts::Held& held, bool charged, int32_t now_ms) {
  if (charged) held.charged_ms = now_ms;
  const int32_t since = held.charged_ms ? now_ms - *held.charged_ms : kCharge.dies_ms;
  if (since < kCharge.dies_ms)
    return 1 - static_cast<float>(std::max(since, 0)) / static_cast<float>(kCharge.dies_ms);
  held.charged_ms.reset();
  return 0;
}

// The ground is lit far about it, wider and narrower over some seconds of its own.
RtcwTrailLight charge_light(const RtcwBoltSource& s, float left, int32_t now_ms) {
  const auto turn = static_cast<double>(now_ms % ((s.entity + 2) * 1000)) / 1000;
  const auto wide = static_cast<float>((core::libm::sin(turn) + 1) / 2);
  const float pale = 0.2f + 0.3f * std::fabs(static_cast<float>(core::libm::sin(now_ms)));
  RtcwTrailLight light{.colour = {pale * left, (0.2f + 0.8f * pale) * left, left},
                       .reach = std::lerp(kCharge.nearest, kCharge.farthest, wide),
                       .times = 2};
  std::ranges::copy(s.body, std::begin(light.at));
  return light;
}

// It crackles somewhere round it, at its feet more than its head.
void crackle(Frame& f, const V3& body, RtcwBolts::Held& held) {
  constexpr int32_t kEveryMs = 30;
  constexpr V3 kFeet{0, 0, -20};
  if (!due(held.crackled_ms, f.now, kEveryMs)) return;
  f.bolts.heard.push_back(
      {.name = kStruckHeard, .at = scatter(f.dice, along(body, kFeet, 1), 256, 256)});
}

void charge_loper(Frame& f, const RtcwBoltSource& s, RtcwBolts::Held& held) {
  const float left = charge_left(held, s.charged, f.now);
  if (left <= 0) return;
  f.bolts.lights.push_back(charge_light(s, left, f.now));
  crackle(f, s.body, held);
}

// A bolt that found a new end snaps: where it strikes the viewer, or on a wall, and that is told
// from thrice as far off, to be fainter.
void snap(Frame& f, RtcwBolts::Held& held, const V3& at, bool strikes) {
  constexpr int32_t kSnapsMs = 100;
  constexpr const char* kOnWalls[] = {"sound/world/electzap1.wav", "sound/world/electzap2.wav",
                                      "sound/world/electzap3.wav"};
  if (!due(held.snapped_ms, f.now, kSnapsMs)) return;
  if (strikes) return f.bolts.heard.push_back({.name = kStruckHeard, .at = at});
  const V3 eye{f.eye.at[0], f.eye.at[1], f.eye.at[2]};
  f.bolts.heard.push_back(
      {.name = kOnWalls[core::int_in(f.dice, 0, 2)], .at = along(eye, along(at, eye, -1), 3)});
}

void throw_loper(Frame& f, const RtcwBoltSource& s, std::span<const RtcwBoltTarget> targets,
                 RtcwBolts::Held& held) {
  constexpr int32_t kStaysMs = 200, kStrikesMs = 50;
  const auto [reach, bolts] = s.charged ? kLoperCharged : kLoperIdles;
  held.ends.resize(bolts);
  const auto viewer = std::ranges::find(targets, true, &RtcwBoltTarget::viewer);
  const bool strikes = s.strikes && viewer != targets.end() && !viewer->dead;
  for (size_t n = 0; n < held.ends.size(); ++n) {
    End& end = held.ends[n];
    const bool away = far_apart(s.body, end.at) > reach;
    if (strikes && (away || f.now >= end.until_ms || f.now - end.since_ms > kStrikesMs)) {
      end = {.at = scatter(f.dice, viewer->at, 12, 32), .since_ms = f.now};
      end.until_ms = f.now + kStrikesMs;
      snap(f, held, end.at, true);
    } else if (away || f.now >= end.until_ms) {
      const auto aim = [&] {
        V3 to = scatter(f.dice, s.body, reach, reach);
        to[2] -= reach / 2;
        return to;
      };
      if (!s.stands || !find_wall(f, s.body, kStaysMs, aim, end)) continue;
      snap(f, held, end.at, false);
    }
    if (far_apart(s.body, end.at) > reach) continue;
    const auto row = static_cast<uint32_t>(n);
    run_bolt(f, s.at, end.at, static_cast<float>(core::range(f.dice, 25, 37)), !s.strikes, row * 7);
  }
  shine_loper(f, s);
  charge_loper(f, s, held);
}

// One that lightning struck throws its light about, a new reach each frame, for as long as it
// shines.
void light_struck(Frame& f, std::span<const RtcwBoltTarget> targets) {
  constexpr float kWidest = 256;
  for (const RtcwBoltTarget& t : targets) {
    if (rtcw_shocked(f.bolts, t.entity, f.now) <= 0) continue;
    RtcwTrailLight& light = f.bolts.lights.emplace_back(RtcwTrailLight{
        .colour = {0.2f, 0.6f, 1}, .reach = static_cast<float>(core::range(f.dice, 0, kWidest))});
    std::ranges::copy(t.at, std::begin(light.at));
  }
}

void throw_coil(Frame& f, const RtcwBoltSource& s, RtcwBolts::Held& held) {
  constexpr float kCreeps = 64;  // the most a bolt's end moves while it stays
  held.ends.resize(4);
  for (size_t n = 0; n < held.ends.size(); ++n) {
    End& end = held.ends[n];
    if (f.now >= end.until_ms) {
      const V3 way = way_to({}, scatter(f.dice, {}, 1, 1));
      const V3 to = along(s.toward, way, s.round);
      const int32_t stays = 1 + core::int_in(f.dice, 0, std::max(1, s.stays_ms) - 1);
      const RtcwBoltMet met = f.sweep(s.at, to);
      end = {.at = along(s.at, along(to, s.at, -1), met.part),
             .since_ms = f.now,
             .until_ms = f.now + stays};
      if (met.part < 1) {
        // Any way along the face it ends on.
        V3 creep = scatter(f.dice, {}, 1, 1);
        creep = way_to({}, along(creep, met.normal, -dot(creep, met.normal)));
        end.creeps = along({}, creep, met.part * kCreeps / static_cast<float>(stays));
      }
    }
    const V3 to = along(end.at, end.creeps, static_cast<float>(end.until_ms - f.now));
    const auto row = static_cast<uint32_t>(n);
    for (int32_t k = 0; k < s.count; ++k)
      run_bolt(f, s.at, to, s.wide, true, row * row * 2 + static_cast<uint32_t>(k) * 40);
  }
  const int32_t wavers = std::max(1, s.wavers);
  if (s.shines <= 0 || f.now / 50 % (wavers + f.now % wavers) != 0) return;
  RtcwTrailLight& light = f.bolts.lights.emplace_back(RtcwTrailLight{.reach = s.shines});
  std::ranges::copy(s.colour, std::begin(light.colour));
  std::ranges::copy(s.at, std::begin(light.at));
}

}  // namespace

void step_rtcw_bolts(RtcwBolts& bolts, std::span<const RtcwBoltSource> sources,
                     std::span<const RtcwBoltTarget> targets, const RtcwGlowEye& eye,
                     int32_t now_ms, core::Rng& dice, const RtcwBoltSweep& sweep) {
  bolts.ribbons.clear();
  bolts.lights.clear();
  bolts.scorches.clear();
  bolts.heard.clear();
  Frame f{.bolts = bolts, .eye = eye, .now = now_ms, .dice = dice, .sweep = sweep};
  for (const RtcwBoltSource& s : sources) {
    RtcwBolts::Held& held = bolts.held[s.entity];
    held.seen_ms = now_ms;
    switch (s.kind) {
      case RtcwBoltKind::kGun:
        throw_gun(f, s, targets, held);
        break;
      case RtcwBoltKind::kLoper:
        throw_loper(f, s, targets, held);
        break;
      case RtcwBoltKind::kCoil:
        throw_coil(f, s, held);
        break;
    }
  }
  light_struck(f, targets);
  // One that stopped, or a clock set back, begins afresh.
  std::erase_if(bolts.held, [now_ms](const auto& h) { return h.second.seen_ms != now_ms; });
  std::erase_if(bolts.shocked, [now_ms](const auto& s) {
    return s.second > now_ms || now_ms - s.second >= kShockedMs;
  });
}

float rtcw_shocked(const RtcwBolts& bolts, int32_t entity, int32_t now_ms) {
  const auto at = bolts.shocked.find(entity);
  if (at == bolts.shocked.end()) return 0;
  return std::clamp(1 - static_cast<float>(now_ms - at->second) / kShockedMs, 0.0f, 1.0f);
}

}  // namespace shooters_edge::client
