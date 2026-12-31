// Return to Castle Wolfenstein's lightning (rtcw_bolts.hpp): the numbers handed to the engine's
// seeking bolts, and what comes back drawn, lit and heard.
//
// ge:summary Lightning's numbers by source, its bolts drawn as ribbons, lit, heard and left
// ge:summary on walls
// ge:keywords rtcw rtcw_bolts step_rtcw_bolts rtcw_shocked lightning tesla loper coil
// ge:keywords seek_law bolt_look
// ge:skill render
// ge:test tests/rtcw_bolts_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_bolts.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "gen3/figure.hpp"

namespace shooters_edge::client {

namespace {

namespace core = ge::core;
using V3 = std::array<float, 3>;
namespace gp = ge::particles;
using Held = RtcwBolts::Held;

constexpr int32_t kShockedMs = 400;

// The map's up is z, the engine's y.
void turn(const V3& from, double (&to)[3]) { to[0] = from[0], to[1] = from[2], to[2] = from[1]; }
V3 turned(const double (&from)[3]) {
  return {static_cast<float>(from[0]), static_cast<float>(from[2]), static_cast<float>(from[1])};
}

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
  bool classic = true;
  core::Rng& dice;
  const RtcwBoltSweep& sweep;
};

double seconds(int32_t ms) { return ms / 1000.0; }

// A bolt's line, `wide` as its picture is, of which the lightning is a part.
gp::BoltLook look_of(float wide, bool classic) {
  constexpr float kDrawn = 0.6f;
  gp::BoltLook look{.lengths = 11,
                    .length_least = 8,
                    .kick = 0.25f,
                    .kick_end = 0.05f,
                    .kick_most = 12,
                    .calm = 0.3f,
                    .forks = 2,
                    .fork_chance = 0.4f,
                    .fork_from = 0.5f,
                    .fork_to = 0.85f,
                    .fork_aside = 0.3f,
                    .width = wide * kDrawn,
                    .width_faded = 0.5f,
                    .width_far = 128,
                    .width_least = 4};
  if (classic) look.writhe = 0;
  return look;
}

// The bolt of row `row` on its mark: a ribbon each for its line and its forks.
void run_bolt(Frame& f, const V3& from, const gp::Seeker& seeker, size_t row, int32_t strand,
              float wide) {
  constexpr float kRuns = 20;  // its picture runs along it, so many units a second
  const gp::BoltMark& mark = seeker.marks[row];
  const uint32_t own = gp::bolt_dice(seeker, static_cast<int>(row), strand);
  double leaves[3], eye[3];
  turn(from, leaves);
  turn({f.eye.at[0], f.eye.at[1], f.eye.at[2]}, eye);
  f.bolts.drawn.points.clear(), f.bolts.drawn.strands.clear();
  gp::draw_bolt(look_of(wide, f.classic), leaves, mark.at, mark.kind == gp::MarkKind::foe, own,
                seconds(f.now) - mark.found_s, eye, f.bolts.drawn);
  // How many times its width its picture is long.
  core::Rng picked = core::make_rng(~own);
  for (const gp::BoltStrand& strand_drawn : f.bolts.drawn.strands) {
    const float picture = static_cast<float>(core::range(picked, 15, 30));
    const float run = kRuns * (1 - static_cast<float>(f.now % 1000) / 1000) / picture;
    RtcwRibbon& ribbon = f.bolts.ribbons.emplace_back();
    ribbon.look = RtcwRibbonLook::kBolt;
    for (const gp::BoltPoint& p :
         std::span(f.bolts.drawn.points).subspan(strand_drawn.first, strand_drawn.count)) {
      RtcwRibbon::Joint& j = ribbon.joints.emplace_back();
      std::ranges::copy(turned(p.at), std::begin(j.at));
      j.made_ms = f.now;
      j.along = run + p.along / picture;
      j.wide = j.widened = p.width;
      j.strength = p.strength;
    }
  }
}

// The frame's marks of what `law` and `source` say, the world asked as this game answers.
void seek(const Frame& f, const gp::SeekLaw& law, const gp::SeekSource& source, Held& held) {
  gp::seek_bolts(
      law, source,
      [&f](const double from[3], const double to[3]) {
        const RtcwBoltMet met =
            f.sweep(turned({from[0], from[1], from[2]}), turned({to[0], to[1], to[2]}));
        gp::SeekHit hit{.fraction = met.part, .open = met.sky};
        turn(met.normal, hit.normal);
        return hit;
      },
      seconds(f.now), held.seeker);
}

constexpr gp::SeekLaw kGunSeeks{.bolts = 4,
                                .look_every_s = 0.2f,
                                .find_cos = 0.8f,
                                .aim_down = 8,
                                .scatter = 6,
                                .scatter_up = 20,
                                .probe = gp::BoltProbe::cone,
                                .tries = 10,
                                .probe_reach = kRtcwBoltReach / 2,
                                .spread_up = 0.646f,
                                .spread_side = 0.785f,
                                .stay_least_s = 1.5f,
                                .stay_most_s = 3,
                                .keep_cos = 0.7f,
                                .watch = 0};

void throw_gun(Frame& f, const RtcwBoltSource& s, std::span<const RtcwBoltTarget> targets,
               Held& held) {
  gp::SeekLaw law = kGunSeeks;
  law.reach = s.reach;
  std::vector<gp::SeekFoe> foes;
  for (const RtcwBoltTarget& t : targets) {
    if (t.dead || t.entity == s.entity || t.team == s.team) continue;
    turn(t.at, foes.emplace_back(gp::SeekFoe{.id = static_cast<uint32_t>(t.entity)}).at);
  }
  const V3 ahead = facing(s.angles);
  gp::SeekSource source{.foes = foes};
  turn(s.at, source.from), turn(s.body, source.bearer), turn(ahead, source.aim);
  seek(f, law, source, held);
  const bool looked = held.seeker.looked_s == seconds(f.now);
  for (size_t n = 0; n < static_cast<size_t>(law.bolts); ++n) {
    const gp::BoltMark& mark = held.seeker.marks[n];
    if (mark.kind == gp::MarkKind::none) continue;
    const V3 end = turned(mark.at);
    if (mark.kind == gp::MarkKind::foe && looked)
      f.bolts.shocked[static_cast<int32_t>(mark.foe)] = f.now;
    if (mark.kind == gp::MarkKind::wall && mark.fresh)
      f.bolts.scorches.push_back({.at = end, .way = way_to(end, s.at)});
    if (far_apart(s.at, end) > s.reach) continue;
    const float wide =
        20 + 5 * static_cast<float>(n % 3) + static_cast<float>(core::range(f.dice, 0, 6));
    const int32_t at_once =
        1 + (f.now % static_cast<int32_t>((n + 2) * (n + 3)) + static_cast<int32_t>(n)) % 2;
    for (int32_t k = 0; k < at_once; ++k) run_bolt(f, s.at, held.seeker, n, k, wide);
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
float charge_left(Held& held, bool charged, int32_t now_ms) {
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
void crackle(Frame& f, const V3& body, Held& held) {
  constexpr int32_t kEveryMs = 30;
  constexpr V3 kFeet{0, 0, -20};
  if (!due(held.crackled_ms, f.now, kEveryMs)) return;
  f.bolts.heard.push_back(
      {.name = kStruckHeard, .at = scatter(f.dice, along(body, kFeet, 1), 256, 256)});
}

void charge_loper(Frame& f, const RtcwBoltSource& s, Held& held) {
  const float left = charge_left(held, s.charged, f.now);
  if (left <= 0) return;
  f.bolts.lights.push_back(charge_light(s, left, f.now));
  crackle(f, s.body, held);
}

// A bolt that found a new end snaps: where it strikes the viewer, or on a wall, and that is told
// from thrice as far off, to be fainter.
void snap(Frame& f, Held& held, const V3& at, bool strikes) {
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
                 Held& held) {
  constexpr int32_t kStrikesMs = 50;
  const auto [reach, bolts] = s.charged ? kLoperCharged : kLoperIdles;
  const auto viewer = std::ranges::find(targets, true, &RtcwBoltTarget::viewer);
  const bool strikes = s.strikes && viewer != targets.end() && !viewer->dead;
  gp::SeekLaw law{.bolts = static_cast<float>(bolts),
                  .look_every_s = 0,
                  .reach = 1e5f,  // its rules said that it strikes
                  .find_cos = -1,
                  .share_foes = 1,
                  .aim_down = 0,
                  .scatter = 12,
                  .scatter_up = 32,
                  .probe = gp::BoltProbe::below,
                  .tries = s.stands ? 10.0f : 0.0f,
                  .probe_reach = reach,
                  .stay_least_s = 0.1f,
                  .stay_most_s = 0.2f};
  gp::SeekSource source;
  turn(s.at, source.from), turn(s.body, source.bearer);
  gp::Seeker& seeker = held.seeker;
  if (strikes) {
    gp::SeekFoe foe{.id = static_cast<uint32_t>(viewer->entity)};
    turn(viewer->at, foe.at);
    source.foes = {&foe, 1};
    const bool struck = seeker.marks[bolts - 1].kind == gp::MarkKind::foe;
    if (!struck || f.now - held.struck_ms > kStrikesMs) {
      held.struck_ms = f.now;
      gp::seek_bolts(
          law, source, [](const double*, const double*) { return gp::SeekHit{}; }, seconds(f.now),
          seeker);
      snap(f, held, turned(seeker.marks[0].at), true);
    }
  } else {
    seek(f, law, source, held);
  }
  for (size_t n = 0; n < bolts; ++n) {
    gp::BoltMark& mark = seeker.marks[n];
    if (mark.kind == gp::MarkKind::none) continue;
    const V3 end = turned(mark.at);
    if (mark.kind == gp::MarkKind::wall && mark.fresh) snap(f, held, end, false);
    if (far_apart(s.body, end) > reach) {  // it looks again at once
      mark.kind = gp::MarkKind::none;
      continue;
    }
    run_bolt(f, s.at, seeker, n, 0, static_cast<float>(core::range(f.dice, 25, 37)));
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

void throw_coil(Frame& f, const RtcwBoltSource& s, Held& held) {
  const gp::SeekLaw law{.bolts = 4,
                        .probe = gp::BoltProbe::around,
                        .tries = 1,
                        .probe_reach = s.round,
                        .stay_least_s = 0.001f,
                        .stay_most_s = std::max(0.001f, static_cast<float>(s.stays_ms) / 1000),
                        .creep = 64};
  gp::SeekSource source;
  turn(s.at, source.from), turn(s.body, source.bearer), turn(s.toward, source.spot);
  turn(way_to(s.at, s.toward), source.aim);
  seek(f, law, source, held);
  for (size_t n = 0; n < static_cast<size_t>(law.bolts); ++n)
    for (int32_t k = 0; k < s.count; ++k) run_bolt(f, s.at, held.seeker, n, k, s.wide);
  const int32_t wavers = std::max(1, s.wavers);
  if (s.shines <= 0 || f.now / 50 % (wavers + f.now % wavers) != 0) return;
  RtcwTrailLight& light = f.bolts.lights.emplace_back(RtcwTrailLight{.reach = s.shines});
  std::ranges::copy(s.colour, std::begin(light.colour));
  std::ranges::copy(s.at, std::begin(light.at));
}

}  // namespace

void step_rtcw_bolts(RtcwBolts& bolts, std::span<const RtcwBoltSource> sources,
                     std::span<const RtcwBoltTarget> targets, const RtcwGlowEye& eye,
                     int32_t now_ms, bool classic, core::Rng& dice, const RtcwBoltSweep& sweep) {
  bolts.ribbons.clear();
  bolts.lights.clear();
  bolts.scorches.clear();
  bolts.heard.clear();
  Frame f{
      .bolts = bolts, .eye = eye, .now = now_ms, .classic = classic, .dice = dice, .sweep = sweep};
  for (const RtcwBoltSource& s : sources) {
    const auto [at, fresh] = bolts.held.try_emplace(s.entity);
    Held& held = at->second;
    if (fresh || now_ms < held.seen_ms) {
      held = {};
      held.seeker = gp::make_seeker(static_cast<uint32_t>(s.entity));
    }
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
