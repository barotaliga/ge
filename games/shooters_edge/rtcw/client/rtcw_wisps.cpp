// The wisps of rtcw_wisps.hpp: when each source gives one off, and what it is.
//
// ge:summary When barrels, cigarettes and mouths give off a wisp, and its size and way
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_wisps smoke barrel cigarette breath puff
// ge:skill render
// ge:test tests/rtcw_wisps_test.cpp
#include "shooters_edge/rtcw/client/rtcw_wisps.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace {

// One source's smoke while it lasts.
struct Smoke {
  int32_t every_ms = 1;
  int32_t for_ms = 1000;  // each wisp's life
  float half = 8;         // half its size when new; it doubles
  float rise = 8, lift = 20;
  float roll = 255;  // the most it turns, degrees a second
  float strength = 0.25f;
};

constexpr Smoke kJustFired{.every_ms = 12, .for_ms = 500};
constexpr Smoke kHot{.every_ms = 35};
constexpr Smoke kHotSwirl{.every_ms = 35, .roll = 595};
constexpr Smoke kTubeSmoke{.every_ms = 59};
constexpr Smoke kCigarette{
    .every_ms = 35, .half = 1, .rise = 6, .lift = 4, .roll = 85, .strength = 0.15f};
constexpr Smoke kSteam{.every_ms = 82,
                       .for_ms = 2000,
                       .half = 6,
                       .rise = 4,
                       .lift = 10,
                       .roll = 136,
                       .strength = 0.2f};

constexpr int32_t kFiredFor = 100, kHotFor = 3000, kTubeFor = 1000;

// Smoke that goes with the wind of the match.
struct Plume {
  int32_t every_ms = 100, for_ms = 1500, for_more = 500, rises_ms = 0;
  float half = 15, half_more = 10;
  float fast = 20;                  // units a second
  float lift = 10;                  // the least it climbs, and what one slower gains
  float shade = 0, shade_more = 1;  // its grey, 1 white
  float strength = 1;
};
constexpr Plume kBrokenGun{.rises_ms = 500, .shade = 0.3f, .strength = 0.4f};
constexpr Plume kCharred{.every_ms = 75,
                         .for_ms = 2800,
                         .for_more = 4000,
                         .half = 40,
                         .half_more = 70,
                         .fast = 50,
                         .lift = 50,
                         .shade_more = 0.1f};

struct Frame {
  RtcwTrails& trails;
  ge::core::Rng& dice;
  int32_t last = 0, now = 0;

  // Whether a clock that ticks every `every` ms did so since the last frame.
  bool due(int32_t every) const { return now / every != last / every; }

  // `share`: how much of its strength is left.
  void rise(const std::array<float, 3>& from, const Smoke& smoke, float share) const {
    if (share <= 0 || !due(smoke.every_ms)) return;
    RtcwPuff& p = trails.puffs.emplace_back();
    p.kind = RtcwPuffKind::kHaze;
    std::ranges::copy(from, std::begin(p.at));
    p.drift[2] = smoke.rise;
    p.pull = -smoke.lift;
    p.from_ms = now;
    p.for_ms = smoke.for_ms;
    p.size = smoke.half + static_cast<float>(ge::core::int_in(dice, 0, 3));
    p.across = smoke.half + static_cast<float>(ge::core::int_in(dice, 0, 3));
    p.grown = 2 * p.size, p.spread = 2 * p.across;
    p.spin = static_cast<float>(ge::core::range(dice, -1, 1)) * smoke.roll;
    p.colour[3] = static_cast<uint8_t>(255 * smoke.strength * share);
  }
};

// A shade past white comes round again from black, as a byte does: the lightest smoke has dark
// puffs in it.
void smoulder(const Frame& f, const std::array<float, 3>& from, const Plume& plume) {
  if (!f.due(plume.every_ms)) return;
  const auto some = [&f] { return static_cast<float>(ge::core::range(f.dice, 0, 1)); };
  float way[3] = {some() * 0.25f, f.trails.wind > 1 ? 0 : f.trails.wind, some()};
  const float length =
      std::max(1e-3f, std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]));
  RtcwPuff& p = f.trails.puffs.emplace_back();
  p.kind = RtcwPuffKind::kDye;
  for (size_t i = 0; i < 3; ++i) p.at[i] = from[i], p.drift[i] = way[i] / length * plume.fast;
  if (p.drift[2] < plume.lift) p.drift[2] += plume.lift;
  p.size = plume.half + some() * plume.half_more;
  p.turn = some() * 360;
  p.from_ms = f.now;
  p.for_ms = plume.for_ms + ge::core::int_in(f.dice, 0, plume.for_more - 1);
  p.rises_ms = plume.rises_ms;
  const auto grey = static_cast<int32_t>((plume.shade + some() * plume.shade_more) * 255);
  std::fill_n(p.colour, 3, static_cast<uint8_t>(grey & 255));
  p.colour[3] = static_cast<uint8_t>(255 * plume.strength);
}

// What is left at `now` of something that lasts `lasts` from `since`: 1 .. 0.
float left_of(int32_t since, int32_t now, int32_t lasts) {
  if (since < 0 || now < since || now - since >= lasts) return 0;
  return 1 - static_cast<float>(now - since) / static_cast<float>(lasts);
}

void breathe(const Frame& f, const RtcwWispBody& body, const std::array<float, 3>& mouth,
             RtcwWisps& wisps) {
  int32_t& next = wisps.breath_ms[body.entity];
  if (f.now < next) return;
  next = f.now + ge::core::int_in(f.dice, 3000, 4000);
  RtcwPuff& p = f.trails.puffs.emplace_back();
  p.kind = RtcwPuffKind::kBreath;
  std::ranges::copy(mouth, std::begin(p.at));
  std::ranges::copy(body.breath, std::begin(p.drift));
  p.from_ms = f.now;
  p.for_ms = 2000;
  p.size = 7, p.grown = 12;
  p.colour[3] = 127;
}

}  // namespace

void step_rtcw_wisps(RtcwWisps& wisps, std::span<const RtcwWispBody> bodies, RtcwTrails& trails,
                     int32_t now_ms, ge::core::Rng& dice) {
  if (wisps.now_ms < 0 || now_ms < wisps.now_ms) {
    wisps = {};
    wisps.now_ms = now_ms;
  }
  const Frame f{trails, dice, wisps.now_ms, now_ms};
  wisps.now_ms = now_ms;
  for (const RtcwWispBody& body : bodies) {
    if (body.barrel == RtcwBarrel::kTube) {
      f.rise(body.muzzle, kTubeSmoke, left_of(body.shot_ms, now_ms, kTubeFor));
    } else if (body.barrel != RtcwBarrel::kCold) {
      f.rise(body.muzzle, body.barrel == RtcwBarrel::kSwirls ? kHotSwirl : kHot,
             left_of(body.hot_ms, now_ms, kHotFor));
      if (left_of(body.shot_ms, now_ms, kFiredFor) > 0) f.rise(body.muzzle, kJustFired, 1);
    }
    if (body.cigarette) f.rise(*body.cigarette, kCigarette, 1);
    if (body.steam) f.rise(*body.steam, kSteam, 1);
    if (body.broken) smoulder(f, *body.broken, kBrokenGun);
    if (body.charred) smoulder(f, *body.charred, kCharred);
    if (body.mouth) breathe(f, body, *body.mouth, wisps);
  }
}

}  // namespace shooters_edge::client
